#pragma once

#include <chrono>
#include <string>

#include "common/platform_socket.h"

namespace room_server::session {

struct Session {
    socket_t socket_fd{kInvalidSocket};
    std::string player_id;
    std::string nickname;
    std::chrono::steady_clock::time_point last_active_at{std::chrono::steady_clock::now()};
};

}  // namespace room_server::session
