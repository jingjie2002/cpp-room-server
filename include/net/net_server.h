#pragma once

#include <atomic>
#include <cstdint>

#include "player/player_manager.h"
#include "room/room_manager.h"
#include "session/session_manager.h"

namespace room_server::net {

class NetServer {
public:
    NetServer();
    ~NetServer();

    NetServer(const NetServer&) = delete;
    NetServer& operator=(const NetServer&) = delete;

    bool run(std::uint16_t port);
    void stop();

private:
    bool initialize_socket_layer();
    void cleanup_socket_layer();

    std::atomic<bool> running_{false};
    room_server::session::SessionManager session_manager_;
    room_server::player::PlayerManager player_manager_;
    room_server::room::RoomManager room_manager_;
};

}  // namespace room_server::net
