#pragma once

#include "event_loop.h"
#include "client_connection.h"

#include <unordered_map>
#include <string>

// ─────────────────────────────────────────────────────────────
//  Config
//
//  All runtime configuration in one place.
//  No hardcoded values scattered through the codebase.
//  Future: load from config file or environment variables.
// ─────────────────────────────────────────────────────────────

struct Config {
    int         port        = 8080;
    int         backlog     = 10;      // listen() queue depth
    std::string host        = "0.0.0.0";
    int         buffer_size = 4096;
};

// ─────────────────────────────────────────────────────────────
//  Logger
//
//  Centralised logging — never scatter std::cout everywhere.
//  Swap implementation (file, syslog, remote) in one place.
// ─────────────────────────────────────────────────────────────

class Logger {
public:
    static void info (const std::string& msg);
    static void error(const std::string& msg);
    static void debug(const std::string& msg);

private:
    static std::string timestamp();
};

// ─────────────────────────────────────────────────────────────
//  Server
//
//  Application layer — orchestrates all layers below it.
//  Does not know about kqueue, newline parsing, or send().
//  Delegates everything to the appropriate layer.
//
//  Owns:
//    - the listening socket (server_fd_)
//    - the event loop (EventLoop)
//    - all client connections (unordered_map fd → ClientConnection)
//    - configuration (Config)
// ─────────────────────────────────────────────────────────────

class Server {
public:

    explicit Server(const Config& config);
    ~Server();

    // Disallow copy
    Server(const Server&)            = delete;
    Server& operator=(const Server&) = delete;

    // Bind, listen, and enter the event loop — never returns
    void start();

private:

    // ── Socket setup ─────────────────────────────────
    void bind_and_listen();
    void set_non_blocking(int fd);

    // ── Event handlers ───────────────────────────────

    // server_fd_ became readable → new client knocking
    void handle_new_connection();

    // A client fd became readable → recv data
    void handle_client_data(int fd);

    // Clean removal: close fd, remove from map, notify others
    void disconnect_client(int fd);

    // ── Messaging ────────────────────────────────────

    // Send to every client except exclude_fd
    void broadcast(const std::string& message, int exclude_fd = -1);

    // ── State ────────────────────────────────────────
    Config      config_;
    int         server_fd_;
    EventLoop   event_loop_;

    // fd → ClientConnection (one object per connected client)
    std::unordered_map<int, ClientConnection> clients_;
};
