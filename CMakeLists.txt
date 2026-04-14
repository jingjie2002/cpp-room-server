cmake_minimum_required(VERSION 3.21)

project(cpp_room_server VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(cpp-room-server
    src/main.cpp
    src/net/net_server.cpp
)

target_include_directories(cpp-room-server PRIVATE include)

if(MSVC)
    target_compile_options(cpp-room-server PRIVATE /W4 /EHsc)
else()
    target_compile_options(cpp-room-server PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    target_link_libraries(cpp-room-server PRIVATE ws2_32)
endif()
