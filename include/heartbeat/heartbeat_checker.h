#pragma once

#include <chrono>
#include <vector>

#include "session/session_manager.h"

namespace room_server::heartbeat {

class HeartbeatChecker {
public:
    using Clock = std::chrono::steady_clock;
    using Duration = Clock::duration;

    static std::vector<socket_t> collect_inactive_sockets(
        const room_server::session::SessionManager& session_manager,
        Clock::time_point now,
        Duration timeout
    ) {
        return session_manager.collect_inactive_before(now - timeout);
    }

    static bool is_timed_out(
        const room_server::session::Session& session,
        Clock::time_point now,
        Duration timeout
    ) {
        return now - session.last_active_at > timeout;
    }
};

}  // namespace room_server::heartbeat
