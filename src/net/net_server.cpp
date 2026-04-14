#include "net/net_server.h"

#include <array>
#include <chrono>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/epoll.h>
#endif

#include "heartbeat/heartbeat_checker.h"
#include "common/logger.h"
#include "common/platform_socket.h"
#include "protocol/message_dispatcher.h"

namespace room_server::net {

namespace {

constexpr int kClientReceiveTimeoutMs = 1000;
constexpr auto kHeartbeatTimeout = std::chrono::seconds(5);
constexpr auto kReconnectWindow = std::chrono::seconds(20);
constexpr int kEpollWaitTimeoutMs = 1000;
constexpr int kMaxEpollEvents = 32;

bool send_text(socket_t socket_fd, const std::string& response) {
    const std::string with_newline = response + "\n";
    std::size_t total_sent = 0;
    while (total_sent < with_newline.size()) {
#if defined(_WIN32)
        const int bytes_sent = send(socket_fd,
                                    with_newline.c_str() + total_sent,
                                    static_cast<int>(with_newline.size() - total_sent),
                                    0);
        if (bytes_sent <= 0) {
            return false;
        }
#else
        const int bytes_sent = static_cast<int>(
            send(socket_fd, with_newline.c_str() + total_sent, with_newline.size() - total_sent, 0));
        if (bytes_sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (bytes_sent == 0) {
            return false;
        }
#endif
        total_sent += static_cast<std::size_t>(bytes_sent);
    }
    return true;
}

void mark_player_offline(const std::optional<room_server::session::Session>& removed,
                         room_server::player::PlayerManager& player_manager) {
    if (removed.has_value() && !removed->player_id.empty()) {
        player_manager.set_offline_reconnectable(
            removed->player_id,
            std::chrono::steady_clock::now() + kReconnectWindow);
        room_server::common::Logger::info("player offline, waiting for reconnect: " + removed->player_id);
    }
}

void cleanup_client(socket_t client_socket,
                    room_server::session::SessionManager& session_manager,
                    room_server::player::PlayerManager& player_manager) {
    const auto removed = session_manager.remove(client_socket);
    mark_player_offline(removed, player_manager);
    room_server::common::close_socket(client_socket);
}

#if !defined(_WIN32)
void cleanup_client(socket_t client_socket,
                    int epoll_fd,
                    std::unordered_map<socket_t, std::string>& pending_reads,
                    room_server::session::SessionManager& session_manager,
                    room_server::player::PlayerManager& player_manager) {
    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, client_socket, nullptr);
    pending_reads.erase(client_socket);
    cleanup_client(client_socket, session_manager, player_manager);
}

bool set_non_blocking(socket_t socket_fd) {
    const int current_flags = fcntl(socket_fd, F_GETFL, 0);
    if (current_flags < 0) {
        return false;
    }
    return fcntl(socket_fd, F_SETFL, current_flags | O_NONBLOCK) == 0;
}
#endif

void cleanup_expired_reconnects(room_server::player::PlayerManager& player_manager,
                                room_server::room::RoomManager& room_manager) {
    const auto expired_players = player_manager.collect_expired_reconnects(std::chrono::steady_clock::now());
    for (const auto& player : expired_players) {
        if (!player.room_id.empty()) {
            room_manager.remove_player(player.room_id, player.player_id);
        }
        room_server::common::Logger::info("reconnect window expired, player removed: " + player.player_id);
    }
}

void cleanup_inactive_clients(room_server::session::SessionManager& session_manager,
                              room_server::player::PlayerManager& player_manager
#if !defined(_WIN32)
                              ,
                              room_server::room::RoomManager& room_manager,
                              int epoll_fd,
                              std::unordered_map<socket_t, std::string>& pending_reads
#endif
) {
    const auto now = std::chrono::steady_clock::now();
    const auto inactive_sockets = room_server::heartbeat::HeartbeatChecker::collect_inactive_sockets(
        session_manager, now, kHeartbeatTimeout);
    for (const auto socket_fd : inactive_sockets) {
        const auto session = session_manager.find(socket_fd);
        if (!session.has_value()) {
            continue;
        }
        if (!room_server::heartbeat::HeartbeatChecker::is_timed_out(*session, now, kHeartbeatTimeout)) {
            continue;
        }

        room_server::common::Logger::warn("heartbeat timeout, closing client");
#if defined(_WIN32)
        cleanup_client(socket_fd, session_manager, player_manager);
#else
        cleanup_client(socket_fd, epoll_fd, pending_reads, session_manager, player_manager);
#endif
    }

    (void)player_manager;
#if !defined(_WIN32)
    (void)room_manager;
#endif
}

bool dispatch_messages(
    socket_t source_socket,
    const room_server::protocol::DispatchResult& result,
    room_server::session::SessionManager& session_manager,
    room_server::player::PlayerManager& player_manager,
    int epoll_fd = -1,
    std::unordered_map<socket_t, std::string>* pending_reads = nullptr
) {
    bool source_alive = true;
    for (const auto& outbound : result.outbound_messages) {
        if (send_text(outbound.socket_fd, outbound.payload)) {
            continue;
        }

        room_server::common::Logger::warn("failed to send response, closing client");
        if (epoll_fd >= 0 && pending_reads != nullptr) {
#if !defined(_WIN32)
            cleanup_client(outbound.socket_fd, epoll_fd, *pending_reads, session_manager, player_manager);
#endif
        } else {
            cleanup_client(outbound.socket_fd, session_manager, player_manager);
        }
        if (outbound.socket_fd == source_socket) {
            source_alive = false;
        }
    }
    return source_alive;
}

#if defined(_WIN32)
void handle_client(socket_t client_socket,
                   room_server::session::SessionManager& session_manager,
                   room_server::player::PlayerManager& player_manager,
                   room_server::room::RoomManager& room_manager) {
    room_server::protocol::MessageDispatcher dispatcher(session_manager, player_manager, room_manager);
    room_server::common::set_socket_recv_timeout(client_socket, kClientReceiveTimeoutMs);

    std::array<char, 1024> buffer{};
    std::string pending_data;
    while (true) {
#if defined(_WIN32)
        const int bytes_read = recv(client_socket, buffer.data(), static_cast<int>(buffer.size() - 1), 0);
#else
        const int bytes_read = static_cast<int>(recv(client_socket, buffer.data(), buffer.size() - 1, 0));
#endif
        if (bytes_read == 0) {
            room_server::common::Logger::info("client disconnected");
            cleanup_client(client_socket, session_manager, player_manager);
            return;
        }
        if (bytes_read < 0) {
            if (room_server::common::is_socket_timeout_error()) {
                const auto session = session_manager.find(client_socket);
                if (session.has_value() && room_server::heartbeat::HeartbeatChecker::is_timed_out(
                                               *session, std::chrono::steady_clock::now(), kHeartbeatTimeout)) {
                    room_server::common::Logger::warn("heartbeat timeout, closing client");
                    cleanup_client(client_socket, session_manager, player_manager);
                    return;
                }
                continue;
            }

            room_server::common::Logger::warn("recv failed, closing client");
            cleanup_client(client_socket, session_manager, player_manager);
            return;
        }

        buffer[static_cast<std::size_t>(bytes_read)] = '\0';
        pending_data.append(buffer.data(), static_cast<std::size_t>(bytes_read));
        session_manager.touch(client_socket);

        std::size_t newline_position = pending_data.find('\n');
        while (newline_position != std::string::npos) {
            std::string line = pending_data.substr(0, newline_position);
            pending_data.erase(0, newline_position + 1);

            while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
                line.pop_back();
            }

            if (!line.empty()) {
                room_server::common::Logger::info("received: " + line);
                const auto result = dispatcher.handle_line(client_socket, line);
                if (!dispatch_messages(client_socket, result, session_manager, player_manager)) {
                    return;
                }
            }

            newline_position = pending_data.find('\n');
        }
    }
}
#endif

#if !defined(_WIN32)
std::string socket_endpoint_text(const sockaddr_in& client_addr) {
    char ip_buffer[INET_ADDRSTRLEN]{};
    const char* ip_text = inet_ntop(AF_INET, &client_addr.sin_addr, ip_buffer, sizeof(ip_buffer));
    const std::string client_ip = ip_text != nullptr ? ip_text : "unknown";
    return client_ip + ":" + std::to_string(ntohs(client_addr.sin_port));
}

void accept_new_clients(socket_t server_socket,
                        int epoll_fd,
                        room_server::session::SessionManager& session_manager,
                        std::unordered_map<socket_t, std::string>& pending_reads) {
    while (true) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        const socket_t client_socket =
            accept(server_socket, reinterpret_cast<sockaddr*>(&client_addr), &client_len);
        if (client_socket == kInvalidSocket) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }

            room_server::common::Logger::warn("accept failed, error=" + room_server::common::last_socket_error());
            break;
        }

        if (!set_non_blocking(client_socket)) {
            room_server::common::Logger::warn("failed to set client socket non-blocking");
            room_server::common::close_socket(client_socket);
            continue;
        }

        epoll_event client_event{};
        client_event.events = EPOLLIN | EPOLLRDHUP;
        client_event.data.fd = client_socket;
        if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_socket, &client_event) != 0) {
            room_server::common::Logger::warn("epoll_ctl add client failed, error=" + room_server::common::last_socket_error());
            room_server::common::close_socket(client_socket);
            continue;
        }

        room_server::session::Session session{};
        session.socket_fd = client_socket;
        session_manager.add(session);
        pending_reads.emplace(client_socket, std::string{});

        room_server::common::Logger::info("client connected from " + socket_endpoint_text(client_addr));
    }
}

bool handle_client_readable(socket_t client_socket,
                            int epoll_fd,
                            std::unordered_map<socket_t, std::string>& pending_reads,
                            room_server::session::SessionManager& session_manager,
                            room_server::player::PlayerManager& player_manager,
                            room_server::protocol::MessageDispatcher& dispatcher) {
    auto pending_it = pending_reads.find(client_socket);
    if (pending_it == pending_reads.end()) {
        return false;
    }

    std::array<char, 1024> buffer{};
    while (true) {
        const int bytes_read = static_cast<int>(recv(client_socket, buffer.data(), buffer.size() - 1, 0));
        if (bytes_read == 0) {
            room_server::common::Logger::info("client disconnected");
            cleanup_client(client_socket, epoll_fd, pending_reads, session_manager, player_manager);
            return false;
        }
        if (bytes_read < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }

            room_server::common::Logger::warn("recv failed, closing client");
            cleanup_client(client_socket, epoll_fd, pending_reads, session_manager, player_manager);
            return false;
        }

        buffer[static_cast<std::size_t>(bytes_read)] = '\0';
        pending_it->second.append(buffer.data(), static_cast<std::size_t>(bytes_read));
        session_manager.touch(client_socket);

        std::size_t newline_position = pending_it->second.find('\n');
        while (newline_position != std::string::npos) {
            std::string line = pending_it->second.substr(0, newline_position);
            pending_it->second.erase(0, newline_position + 1);

            while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
                line.pop_back();
            }

            if (!line.empty()) {
                room_server::common::Logger::info("received: " + line);
                const auto result = dispatcher.handle_line(client_socket, line);
                if (!dispatch_messages(
                        client_socket, result, session_manager, player_manager, epoll_fd, &pending_reads)) {
                    return false;
                }

                pending_it = pending_reads.find(client_socket);
                if (pending_it == pending_reads.end()) {
                    return false;
                }
            }

            newline_position = pending_it->second.find('\n');
        }
    }

    return true;
}

bool run_epoll_loop(socket_t server_socket,
                    std::atomic<bool>& running,
                    room_server::session::SessionManager& session_manager,
                    room_server::player::PlayerManager& player_manager,
                    room_server::room::RoomManager& room_manager) {
    if (!set_non_blocking(server_socket)) {
        room_server::common::Logger::error("failed to set server socket non-blocking");
        room_server::common::close_socket(server_socket);
        return false;
    }

    const int epoll_fd = epoll_create1(0);
    if (epoll_fd < 0) {
        room_server::common::Logger::error("epoll_create1 failed, error=" + room_server::common::last_socket_error());
        room_server::common::close_socket(server_socket);
        return false;
    }

    epoll_event listen_event{};
    listen_event.events = EPOLLIN;
    listen_event.data.fd = server_socket;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_socket, &listen_event) != 0) {
        room_server::common::Logger::error("epoll_ctl add listen socket failed, error=" +
                                           room_server::common::last_socket_error());
        room_server::common::close_socket(server_socket);
        room_server::common::close_socket(epoll_fd);
        return false;
    }

    room_server::protocol::MessageDispatcher dispatcher(session_manager, player_manager, room_manager);
    std::unordered_map<socket_t, std::string> pending_reads;
    std::array<epoll_event, kMaxEpollEvents> events{};
    auto last_maintenance_at = std::chrono::steady_clock::now();

    running = true;

    while (running) {
        const int ready_count =
            epoll_wait(epoll_fd, events.data(), static_cast<int>(events.size()), kEpollWaitTimeoutMs);
        if (ready_count < 0) {
            if (errno == EINTR) {
                continue;
            }

            room_server::common::Logger::error("epoll_wait failed, error=" + room_server::common::last_socket_error());
            break;
        }

        for (int index = 0; index < ready_count; ++index) {
            const auto& event = events[static_cast<std::size_t>(index)];
            const socket_t socket_fd = event.data.fd;

            if (socket_fd == server_socket) {
                accept_new_clients(server_socket, epoll_fd, session_manager, pending_reads);
                continue;
            }

            if ((event.events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) != 0) {
                room_server::common::Logger::info("client disconnected");
                cleanup_client(socket_fd, epoll_fd, pending_reads, session_manager, player_manager);
                continue;
            }

            if ((event.events & EPOLLIN) != 0) {
                handle_client_readable(
                    socket_fd, epoll_fd, pending_reads, session_manager, player_manager, dispatcher);
            }
        }

        const auto now = std::chrono::steady_clock::now();
        if (now - last_maintenance_at >= std::chrono::seconds(1)) {
            cleanup_inactive_clients(session_manager, player_manager, room_manager, epoll_fd, pending_reads);
            cleanup_expired_reconnects(player_manager, room_manager);
            last_maintenance_at = now;
        }
    }

    std::vector<socket_t> remaining_sockets;
    remaining_sockets.reserve(pending_reads.size());
    for (const auto& [socket_fd, buffer] : pending_reads) {
        (void)buffer;
        remaining_sockets.push_back(socket_fd);
    }
    for (const auto socket_fd : remaining_sockets) {
        cleanup_client(socket_fd, epoll_fd, pending_reads, session_manager, player_manager);
    }

    room_server::common::close_socket(server_socket);
    room_server::common::close_socket(epoll_fd);
    return true;
}
#endif

}  // namespace

NetServer::NetServer() = default;

NetServer::~NetServer() {
    cleanup_socket_layer();
}

bool NetServer::run(std::uint16_t port) {
    if (!initialize_socket_layer()) {
        return false;
    }

    const socket_t server_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server_socket == kInvalidSocket) {
        room_server::common::Logger::error("failed to create socket, error=" + room_server::common::last_socket_error());
        return false;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);

    const int enable = 1;
#if defined(_WIN32)
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&enable), sizeof(enable));
#else
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable));
#endif

    if (bind(server_socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        room_server::common::Logger::error("bind failed, error=" + room_server::common::last_socket_error());
        room_server::common::close_socket(server_socket);
        return false;
    }

    if (listen(server_socket, 8) != 0) {
        room_server::common::Logger::error("listen failed, error=" + room_server::common::last_socket_error());
        room_server::common::close_socket(server_socket);
        return false;
    }

    room_server::common::Logger::info("server listening on port " + std::to_string(port));

#if defined(_WIN32)
    running_ = true;
    std::thread([this]() {
        while (running_) {
            cleanup_expired_reconnects(player_manager_, room_manager_);
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }).detach();

    while (running_) {
        sockaddr_in client_addr{};
        int client_len = sizeof(client_addr);
        const socket_t client_socket =
            accept(server_socket, reinterpret_cast<sockaddr*>(&client_addr), &client_len);
        if (client_socket == kInvalidSocket) {
            room_server::common::Logger::warn("accept failed, error=" + room_server::common::last_socket_error());
            continue;
        }

        char ip_buffer[INET_ADDRSTRLEN]{};
        const char* ip_text = inet_ntop(AF_INET, &client_addr.sin_addr, ip_buffer, sizeof(ip_buffer));
        const std::string client_ip = ip_text != nullptr ? ip_text : "unknown";
        room_server::common::Logger::info(
            "client connected from " + client_ip + ":" + std::to_string(ntohs(client_addr.sin_port)));

        room_server::session::Session session{};
        session.socket_fd = client_socket;
        session_manager_.add(session);

        std::thread(
            handle_client, client_socket, std::ref(session_manager_), std::ref(player_manager_), std::ref(room_manager_))
            .detach();
    }

    room_server::common::close_socket(server_socket);
    return true;
#else
    return run_epoll_loop(server_socket, running_, session_manager_, player_manager_, room_manager_);
#endif
}

void NetServer::stop() {
    running_ = false;
}

bool NetServer::initialize_socket_layer() {
#if defined(_WIN32)
    WSADATA wsa_data{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        room_server::common::Logger::error("WSAStartup failed");
        return false;
    }
#endif
    return true;
}

void NetServer::cleanup_socket_layer() {
#if defined(_WIN32)
    WSACleanup();
#endif
}

}  // namespace room_server::net
