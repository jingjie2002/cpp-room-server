#pragma once

#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "player/player.h"

namespace room_server::player {

class PlayerManager {
public:
    void set_online(const std::string& player_id, const std::string& nickname) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto& player = players_[player_id];
        player.player_id = player_id;
        player.nickname = nickname;
        player.online = true;
        player.reconnectable = false;
        player.reconnect_deadline = std::chrono::steady_clock::time_point{};
    }

    void set_offline_reconnectable(const std::string& player_id, std::chrono::steady_clock::time_point deadline) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = players_.find(player_id);
        if (it != players_.end()) {
            it->second.online = false;
            it->second.reconnectable = true;
            it->second.reconnect_deadline = deadline;
        }
    }

    bool set_room(const std::string& player_id, const std::string& room_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = players_.find(player_id);
        if (it == players_.end()) {
            return false;
        }
        it->second.room_id = room_id;
        return true;
    }

    bool clear_room(const std::string& player_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = players_.find(player_id);
        if (it == players_.end()) {
            return false;
        }
        it->second.room_id.clear();
        return true;
    }

    std::optional<Player> find(const std::string& player_id) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = players_.find(player_id);
        if (it == players_.end()) {
            return std::nullopt;
        }
        return it->second;
    }

    std::optional<Player> find_reconnectable(const std::string& player_id,
                                             std::chrono::steady_clock::time_point now) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = players_.find(player_id);
        if (it == players_.end()) {
            return std::nullopt;
        }
        if (it->second.online || !it->second.reconnectable || now > it->second.reconnect_deadline) {
            return std::nullopt;
        }
        return it->second;
    }

    std::vector<Player> collect_expired_reconnects(std::chrono::steady_clock::time_point now) {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Player> expired_players;
        for (auto it = players_.begin(); it != players_.end();) {
            if (!it->second.online && it->second.reconnectable && now > it->second.reconnect_deadline) {
                expired_players.push_back(it->second);
                it = players_.erase(it);
            } else {
                ++it;
            }
        }
        return expired_players;
    }

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, Player> players_;
};

}  // namespace room_server::player
