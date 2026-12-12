#pragma once

#include <chrono>
#include <vector>
#include <string>

#include "player/player_manager.h"
#include "protocol/message_parser.h"
#include "room/room_manager.h"
#include "session/session_manager.h"

namespace room_server::protocol {

struct OutboundMessage {
    socket_t socket_fd{kInvalidSocket};
    std::string payload;
};

struct DispatchResult {
    std::vector<OutboundMessage> outbound_messages;
};

class MessageDispatcher {
public:
    MessageDispatcher(room_server::session::SessionManager& session_manager,
                      room_server::player::PlayerManager& player_manager,
                      room_server::room::RoomManager& room_manager)
        : session_manager_(session_manager), player_manager_(player_manager), room_manager_(room_manager) {}

    DispatchResult handle_line(socket_t socket_fd, const std::string& line) const {
        const auto parsed = MessageParser::parse(line);
        if (!parsed.has_value()) {
            return single(socket_fd, "ERROR|BAD_FORMAT");
        }

        if (parsed->command == "PING") {
            return single(socket_fd, "PONG");
        }

        if (parsed->command == "HEARTBEAT") {
            return single(socket_fd, "OK|HEARTBEAT");
        }

        if (parsed->command == "LOGIN") {
            if (parsed->args.size() != 2 || parsed->args[0].empty() || parsed->args[1].empty()) {
                return single(socket_fd, "ERROR|LOGIN_USAGE");
            }

            const auto existing = session_manager_.find_by_player_id(parsed->args[0]);
            if (existing.has_value() && existing->socket_fd != socket_fd) {
                return single(socket_fd, "ERROR|PLAYER_ALREADY_ONLINE");
            }

            const auto existing_player = player_manager_.find(parsed->args[0]);
            if (existing_player.has_value() && !existing_player->online && existing_player->reconnectable &&
                std::chrono::steady_clock::now() <= existing_player->reconnect_deadline) {
                return single(socket_fd, "ERROR|USE_RECONNECT");
            }

            const std::string& player_id = parsed->args[0];
            const std::string& nickname = parsed->args[1];
            if (!session_manager_.bind_player(socket_fd, player_id, nickname)) {
                return single(socket_fd, "ERROR|SESSION_NOT_FOUND");
            }

            player_manager_.set_online(player_id, nickname);
            return single(socket_fd, "OK|LOGIN|" + player_id + "|" + nickname);
        }

        if (parsed->command == "RECONNECT") {
            if (parsed->args.size() != 1 || parsed->args[0].empty()) {
                return single(socket_fd, "ERROR|RECONNECT_USAGE");
            }

            const auto reconnect_player =
                player_manager_.find_reconnectable(parsed->args[0], std::chrono::steady_clock::now());
            if (!reconnect_player.has_value()) {
                return single(socket_fd, "ERROR|RECONNECT_EXPIRED");
            }

            if (!session_manager_.bind_player(socket_fd, reconnect_player->player_id, reconnect_player->nickname)) {
                return single(socket_fd, "ERROR|SESSION_NOT_FOUND");
            }

            player_manager_.set_online(reconnect_player->player_id, reconnect_player->nickname);
            player_manager_.set_room(reconnect_player->player_id, reconnect_player->room_id);
            const std::string room_id = reconnect_player->room_id.empty() ? "NONE" : reconnect_player->room_id;
            auto result = single(socket_fd, "OK|RECONNECT|" + reconnect_player->player_id + "|" + room_id);
            if (!reconnect_player->room_id.empty()) {
                append_room_message(result, room_id, "ROOM_BACK|" + room_id + "|" + reconnect_player->player_id,
                                    reconnect_player->player_id);
            }
            return result;
        }

        const auto session = session_manager_.find(socket_fd);
        if (!session.has_value() || session->player_id.empty()) {
            return single(socket_fd, "ERROR|NOT_LOGGED_IN");
        }

        if (parsed->command == "WHOAMI") {
            const auto player = player_manager_.find(session->player_id);
            const std::string room_id =
                player.has_value() && !player->room_id.empty() ? player->room_id : "NONE";
            return single(socket_fd, "OK|WHOAMI|" + session->player_id + "|" + session->nickname + "|" + room_id);
        }

        const auto player = player_manager_.find(session->player_id);
        if (!player.has_value()) {
            return single(socket_fd, "ERROR|PLAYER_NOT_FOUND");
        }

        if (parsed->command == "CREATE_ROOM") {
            if (parsed->args.size() != 1 || parsed->args[0].empty()) {
                return single(socket_fd, "ERROR|CREATE_ROOM_USAGE");
            }
            if (!player->room_id.empty()) {
                return single(socket_fd, "ERROR|ALREADY_IN_ROOM");
            }

            const std::string& room_id = parsed->args[0];
            if (!room_manager_.create_room(room_id, session->player_id)) {
                return single(socket_fd, "ERROR|ROOM_ALREADY_EXISTS");
            }
            player_manager_.set_room(session->player_id, room_id);
            return single(socket_fd, "OK|CREATE_ROOM|" + room_id);
        }

        if (parsed->command == "JOIN_ROOM") {
            if (parsed->args.size() != 1 || parsed->args[0].empty()) {
                return single(socket_fd, "ERROR|JOIN_ROOM_USAGE");
            }
            if (!player->room_id.empty()) {
                return single(socket_fd, "ERROR|ALREADY_IN_ROOM");
            }

            const std::string& room_id = parsed->args[0];
            if (!room_manager_.add_player(room_id, session->player_id)) {
                return single(socket_fd, "ERROR|ROOM_NOT_FOUND");
            }
            player_manager_.set_room(session->player_id, room_id);
            return single(socket_fd, "OK|JOIN_ROOM|" + room_id);
        }

        if (parsed->command == "LEAVE_ROOM") {
            if (player->room_id.empty()) {
                return single(socket_fd, "ERROR|NOT_IN_ROOM");
            }

            const std::string room_id = player->room_id;
            room_manager_.remove_player(room_id, session->player_id);
            player_manager_.clear_room(session->player_id);
            return single(socket_fd, "OK|LEAVE_ROOM|" + room_id);
        }

        if (parsed->command == "CHAT") {
            if (parsed->args.size() != 1 || parsed->args[0].empty()) {
                return single(socket_fd, "ERROR|CHAT_USAGE");
            }
            if (player->room_id.empty()) {
                return single(socket_fd, "ERROR|NOT_IN_ROOM");
            }

            DispatchResult result{};
            const std::string payload =
                "ROOM_MSG|" + player->room_id + "|" + session->player_id + "|" + session->nickname + "|" + parsed->args[0];
            append_room_message(result, player->room_id, payload);
            if (result.outbound_messages.empty()) {
                return single(socket_fd, "ERROR|ROOM_EMPTY");
            }
            return result;
        }

        return single(socket_fd, "ERROR|UNSUPPORTED_COMMAND");
    }

private:
    void append_room_message(DispatchResult& result, const std::string& room_id,
                             const std::string& payload, const std::string& excluded_player = {}) const {
        for (const auto& member_id : room_manager_.members_of(room_id)) {
            if (member_id == excluded_player) {
                continue;
            }
            if (const auto session = session_manager_.find_by_player_id(member_id)) {
                result.outbound_messages.push_back({session->socket_fd, payload});
            }
        }
    }

    static DispatchResult single(socket_t socket_fd, const std::string& payload) {
        DispatchResult result{};
        result.outbound_messages.push_back(OutboundMessage{socket_fd, payload});
        return result;
    }

    room_server::session::SessionManager& session_manager_;
    room_server::player::PlayerManager& player_manager_;
    room_server::room::RoomManager& room_manager_;
};

}  // namespace room_server::protocol
