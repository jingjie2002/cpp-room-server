#pragma once

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

namespace room_server::common {

class Logger {
public:
    static void info(const std::string& message) {
        log("INFO", message);
    }

    static void warn(const std::string& message) {
        log("WARN", message);
    }

    static void error(const std::string& message) {
        log("ERROR", message);
    }

private:
    static void log(const char* level, const std::string& message) {
        static std::mutex mutex;
        std::lock_guard<std::mutex> lock(mutex);

        const auto now = std::chrono::system_clock::now();
        const auto time_t = std::chrono::system_clock::to_time_t(now);

        std::tm tm_snapshot{};
#if defined(_WIN32)
        localtime_s(&tm_snapshot, &time_t);
#else
        localtime_r(&time_t, &tm_snapshot);
#endif

        std::ostringstream oss;
        oss << "[" << std::put_time(&tm_snapshot, "%Y-%m-%d %H:%M:%S") << "]"
            << "[" << level << "] " << message;

        std::cout << oss.str() << std::endl;
    }
};

}  // namespace room_server::common
