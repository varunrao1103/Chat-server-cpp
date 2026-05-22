cmake_minimum_required(VERSION 3.20)
project(ChatServer VERSION 1.0 LANGUAGES CXX)

# ── Language standard ────────────────────────────────
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Generates compile_commands.json for clangd / IDE support
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ── Build type defaults to Debug ─────────────────────
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")

# ── Compiler warnings ────────────────────────────────
add_compile_options(-Wall -Wextra -Wpedantic)

# ── Sanitizers in Debug builds ───────────────────────
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-fsanitize=address,undefined)
    add_link_options(-fsanitize=address,undefined)
endif()

# ── Sources ──────────────────────────────────────────
set(SOURCES
    src/main.cpp
    src/server.cpp
    src/client_connection.cpp
    src/event_loop.cpp
    src/protocol.cpp
)

add_executable(chat_server ${SOURCES})

# ── Include paths ────────────────────────────────────
target_include_directories(chat_server PRIVATE include/)

# ── Release optimizations ────────────────────────────
target_compile_options(chat_server PRIVATE
    $<$<CONFIG:Release>:-O3 -DNDEBUG>
    $<$<CONFIG:Debug>:  -g  -O0>
)
