#pragma once

#include <algorithm>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "room/room.h"

namespace room_server::room {

class RoomManager {
public:
    bool create_room(const std::string& room_id, const std::string& player_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (rooms_.count(room_id) != 0U) {
            return false;
        }

        Room room{};
        room.room_id = room_id;
        room.player_ids.push_back(player_id);
        rooms_[room_id] = std::move(room);
        return true;
    }

    bool add_player(const std::string& room_id, const std::string& player_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = rooms_.find(room_id);
        if (it == rooms_.end()) {
            return false;
        }

        auto& members = it->second.player_ids;
        if (std::find(members.begin(), members.end(), player_id) == members.end()) {
            members.push_back(player_id);
        }
        return true;
    }

    bool remove_player(const std::string& room_id, const std::string& player_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = rooms_.find(room_id);
        if (it == rooms_.end()) {
            return false;
        }

        auto& members = it->second.player_ids;
        const auto member_it = std::remove(members.begin(), members.end(), player_id);
        if (member_it == members.end()) {
            return false;
        }
        members.erase(member_it, members.end());

        if (members.empty()) {
            rooms_.erase(it);
        }
        return true;
    }

    std::vector<std::string> members_of(const std::string& room_id) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = rooms_.find(room_id);
        if (it == rooms_.end()) {
            return {};
        }
        return it->second.player_ids;
    }

    std::optional<Room> find(const std::string& room_id) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = rooms_.find(room_id);
        if (it == rooms_.end()) {
            return std::nullopt;
        }
        return it->second;
    }

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, Room> rooms_;
};

}  // namespace room_server::room
