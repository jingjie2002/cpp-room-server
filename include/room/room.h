#pragma once

#include <string>
#include <vector>

namespace room_server::room {

struct Room {
    std::string room_id;
    std::vector<std::string> player_ids;
};

}  // namespace room_server::room
