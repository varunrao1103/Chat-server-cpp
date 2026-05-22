#include "server.h"
#include "protocol.h"

#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdexcept>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <ctime>

// ═════════════════════════════════════════════════════════════
//  Logger
// ═════════════════════════════════════════════════════════════

std::string Logger::timestamp() {
    auto now  = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    std::ostringstream oss;
    oss << std::put_time(std::localtime(&time), "%H:%M:%S");
    return oss.str();
}

void Logger::info(const std::string& msg) {
    std::cout << "[" << timestamp() << "] [INFO]  " << msg << "\n";
}

void Logger::error(const std::string& msg) {
    std::cerr << "[" << timestamp() << "] [ERROR] " << msg << "\n";
}

void Logger::debug(const std::string& msg) {
#ifndef NDEBUG
    std::cout << "[" << timestamp() << "] [DEBUG] " << msg << "\n";
#endif
}

// ═════════════════════════════════════════════════════════════
//  Server
// ═════════════════════════════════════════════════════════════

// ── Constructor / Destructor ─────────────────────────────────

Server::Server(const Config& config)
    : config_(config)
    , server_fd_(-1)
    , event_loop_()    // kqueue created here
    , clients_()
{}

Server::~Server() {
    if (server_fd_ != -1) {
        close(server_fd_);
    }
}

// ── start() ─────────────────────────────────────────────────
//
//  Entry point. Bind, listen, then enter the event loop.
//  Never returns (until process is killed).

void Server::start() {
    bind_and_listen();

    // Register the server socket — fires on every new connection
    event_loop_.add_fd(server_fd_);

    Logger::info("Chat server running on port "
                 + std::to_string(config_.port));
    Logger::info("Waiting for connections...");

    // ── Event loop ───────────────────────────────────
    while (true) {

        // Block until one or more fds are ready.
        // Returns only the fds that actually have activity.
        std::vector<int> ready_fds = event_loop_.wait_for_events();

        for (int fd : ready_fds) {

            if (fd == server_fd_) {
                // Doorbell rang — new client connecting
                handle_new_connection();
            }
            else {
                // Existing client sent data
                handle_client_data(fd);
            }
        }
    }
}

// ── bind_and_listen() ────────────────────────────────────────

void Server::bind_and_listen() {
    server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ == -1) {
        throw std::runtime_error(
            std::string("socket() failed: ") + strerror(errno)
        );
    }

    // Allow port reuse immediately after restart
    int opt = 1;
    setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    set_non_blocking(server_fd_);

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(config_.port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd_,
             reinterpret_cast<sockaddr*>(&addr),
             sizeof(addr)) == -1) {
        throw std::runtime_error(
            std::string("bind() failed: ") + strerror(errno)
        );
    }

    if (listen(server_fd_, config_.backlog) == -1) {
        throw std::runtime_error(
            std::string("listen() failed: ") + strerror(errno)
        );
    }

    Logger::info("Listening on port " + std::to_string(config_.port));
}

// ── set_non_blocking() ───────────────────────────────────────

void Server::set_non_blocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        throw std::runtime_error(
            std::string("fcntl F_GETFL failed: ") + strerror(errno)
        );
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        throw std::runtime_error(
            std::string("fcntl F_SETFL failed: ") + strerror(errno)
        );
    }
}

// ── handle_new_connection() ──────────────────────────────────
//
//  server_fd_ became readable = a client is waiting to connect.
//  Drain all pending connections in a loop (there may be more
//  than one queued up when the server was briefly busy).

void Server::handle_new_connection() {

    while (true) {
        int client_fd = accept(server_fd_, nullptr, nullptr);

        if (client_fd == -1) {
            if (errno == EWOULDBLOCK || errno == EAGAIN) {
                // No more pending connections
                break;
            }
            Logger::error("accept() failed: " + std::string(strerror(errno)));
            break;
        }

        set_non_blocking(client_fd);

        // Register new client with kqueue — kernel watches it from now on
        event_loop_.add_fd(client_fd);

        // Create the stateful connection object
        clients_.emplace(client_fd, ClientConnection(client_fd));

        Logger::info("Client connected (fd=" + std::to_string(client_fd) + ")");

        // Ask them for a username — Protocol layer formats the message
        clients_.at(client_fd).send_message(Protocol::username_prompt());
    }
}

// ── handle_client_data() ─────────────────────────────────────
//
//  A client fd is readable — recv() and process.
//
//  Layers at work here:
//    1. We recv() raw bytes              (socket layer)
//    2. Append to connection's buffer    (connection layer)
//    3. Protocol extracts messages       (protocol layer)
//    4. We act on parsed messages        (application layer)

void Server::handle_client_data(int fd) {

    // Retrieve the connection object for this fd
    auto it = clients_.find(fd);
    if (it == clients_.end()) {
        // Unknown fd — shouldn't happen, but be safe
        Logger::error("Data on unknown fd=" + std::to_string(fd));
        return;
    }

    ClientConnection& conn = it->second;

    // ── Receive raw bytes ────────────────────────────
    char buffer[4096] = {0};

    int bytes_received = recv(fd, buffer, sizeof(buffer), 0);

    if (bytes_received > 0) {
        // Accumulate bytes in the connection's input buffer
        conn.append_to_buffer(buffer, bytes_received);

        // ── Protocol layer: extract complete messages ─
        // Partial data stays in conn.buffer() for next recv()
        std::vector<std::string> messages =
            Protocol::extract_messages(conn.buffer());

        for (const std::string& raw_line : messages) {

            // ── Application layer: act on parsed message ──
            Message msg = Protocol::parse(raw_line, conn.username());

            switch (msg.type) {

                case Message::Type::SetUsername: {
                    std::string old_name = conn.username();
                    conn.set_username(msg.content);

                    if (old_name.empty()) {
                        // First time setting username — announce arrival
                        Logger::info("fd=" + std::to_string(fd)
                                     + " set username: " + msg.content);
                        broadcast(
                            Protocol::format_server(msg.content + " has joined the chat"),
                            fd
                        );
                        conn.send_message(
                            Protocol::format_server("You joined as " + msg.content)
                        );
                    }
                    else {
                        // Changing username
                        Logger::info("fd=" + std::to_string(fd)
                                     + " renamed: " + old_name
                                     + " → " + msg.content);
                        broadcast(
                            Protocol::format_server(old_name + " is now known as " + msg.content),
                            -1   // include everyone
                        );
                    }
                    break;
                }

                case Message::Type::Chat: {
                    if (!conn.has_username()) {
                        conn.send_message(
                            Protocol::format_server("Please set your username first: /name <username>")
                        );
                        break;
                    }

                    std::string formatted =
                        Protocol::format_chat(conn.username(), msg.content);

                    Logger::debug(formatted);

                    // Broadcast to everyone except sender
                    broadcast(formatted, fd);
                    break;
                }

                case Message::Type::Unknown: {
                    conn.send_message(
                        Protocol::format_server("Unknown command: " + msg.content)
                    );
                    break;
                }
            }
        }
    }
    else if (bytes_received == 0) {
        // Client closed connection cleanly (TCP FIN received)
        disconnect_client(fd);
    }
    else {
        // recv() returned -1
        if (errno != EWOULDBLOCK && errno != EAGAIN) {
            Logger::error("recv() error on fd=" + std::to_string(fd)
                          + ": " + strerror(errno));
            disconnect_client(fd);
        }
        // EWOULDBLOCK = rare with kqueue, just skip
    }
}

// ── disconnect_client() ──────────────────────────────────────
//
//  Full cleanup:
//    1. Announce departure
//    2. Deregister from kqueue
//    3. Close socket
//    4. Remove from client map

void Server::disconnect_client(int fd) {
    auto it = clients_.find(fd);
    if (it == clients_.end()) return;

    std::string username = it->second.username();
    std::string display  = username.empty()
                           ? "fd=" + std::to_string(fd)
                           : username;

    Logger::info("Client disconnected: " + display);

    // Notify others if the client had a username
    if (!username.empty()) {
        broadcast(
            Protocol::format_server(username + " has left the chat"),
            fd   // don't send to the disconnecting client
        );
    }

    // Remove from kqueue BEFORE closing
    event_loop_.remove_fd(fd);

    // Close the socket
    close(fd);

    // Remove from our map — destructs the ClientConnection object
    clients_.erase(it);
}

// ── broadcast() ─────────────────────────────────────────────
//
//  Send a message to all connected clients.
//  exclude_fd = -1 → send to everyone (server announcements)
//  exclude_fd = N  → skip that fd (don't echo back to sender)

void Server::broadcast(const std::string& message, int exclude_fd) {
    for (auto& [fd, conn] : clients_) {
        if (fd != exclude_fd) {
            conn.send_message(message);
        }
    }
}
