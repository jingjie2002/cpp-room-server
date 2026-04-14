#pragma once

#include <optional>
#include <string>
#include <vector>

namespace room_server::protocol {

struct ParsedMessage {
    std::string command;
    std::vector<std::string> args;
};

class MessageParser {
public:
    static std::optional<ParsedMessage> parse(const std::string& line) {
        if (line.empty()) {
            return std::nullopt;
        }

        ParsedMessage parsed{};
        std::size_t start = 0;
        while (true) {
            const std::size_t position = line.find('|', start);
            const std::string token = line.substr(start, position == std::string::npos ? std::string::npos : position - start);

            if (parsed.command.empty()) {
                parsed.command = token;
            } else {
                parsed.args.push_back(token);
            }

            if (position == std::string::npos) {
                break;
            }
            start = position + 1;
        }

        if (parsed.command.empty()) {
            return std::nullopt;
        }

        return parsed;
    }
};

}  // namespace room_server::protocol
