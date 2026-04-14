#pragma once

#include <chrono>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

#include "session/session.h"

namespace room_server::session {

class SessionManager {
public:
    void add(Session session) {
        std::lock_guard<std::mutex> lock(mutex_);
        sessions_[session.socket_fd] = std::move(session);
    }

    void touch(socket_t socket_fd) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = sessions_.find(socket_fd);
        if (it != sessions_.end()) {
            it->second.last_active_at = std::chrono::steady_clock::now();
        }
    }

    bool bind_player(socket_t socket_fd, const std::string& player_id, const std::string& nickname) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = sessions_.find(socket_fd);
        if (it == sessions_.end()) {
            return false;
        }

        it->second.player_id = player_id;
        it->second.nickname = nickname;
        it->second.last_active_at = std::chrono::steady_clock::now();
        return true;
    }

    std::optional<Session> find(socket_t socket_fd) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = sessions_.find(socket_fd);
        if (it == sessions_.end()) {
            return std::nullopt;
        }
        return it->second;
    }

    std::optional<Session> find_by_player_id(const std::string& player_id) const {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& [socket_fd, session] : sessions_) {
            (void)socket_fd;
            if (session.player_id == player_id) {
                return session;
            }
        }
        return std::nullopt;
    }

    std::optional<Session> remove(socket_t socket_fd) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = sessions_.find(socket_fd);
        if (it == sessions_.end()) {
            return std::nullopt;
        }
        auto removed = it->second;
        sessions_.erase(socket_fd);
        return removed;
    }

    std::vector<socket_t> collect_inactive_before(std::chrono::steady_clock::time_point deadline) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<socket_t> inactive_sockets;
        inactive_sockets.reserve(sessions_.size());
        for (const auto& [socket_fd, session] : sessions_) {
            if (session.last_active_at < deadline) {
                inactive_sockets.push_back(socket_fd);
            }
        }
        return inactive_sockets;
    }

private:
    mutable std::mutex mutex_;
    std::unordered_map<socket_t, Session> sessions_;
};

}  // namespace room_server::session
