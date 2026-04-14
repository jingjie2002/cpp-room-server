#pragma once

#include <chrono>
#include <string>

namespace room_server::player {

struct Player {
    std::string player_id;
    std::string nickname;
    std::string room_id;
    bool online{false};
    bool reconnectable{false};
    std::chrono::steady_clock::time_point reconnect_deadline{};
};

}  // namespace room_server::player
