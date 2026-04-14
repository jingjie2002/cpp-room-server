#include <cstdint>
#include <exception>
#include <iostream>
#include <string>

#include "common/logger.h"
#include "net/net_server.h"

int main(int argc, char* argv[]) {
    std::uint16_t port = 9000;
    if (argc >= 2) {
        try {
            port = static_cast<std::uint16_t>(std::stoi(argv[1]));
        } catch (const std::exception&) {
            room_server::common::Logger::error("invalid port argument");
            return 1;
        }
    }

    room_server::common::Logger::info("starting cpp-room-server");

    room_server::net::NetServer server;
    if (!server.run(port)) {
        room_server::common::Logger::error("server exited with failure");
        return 1;
    }

    return 0;
}
