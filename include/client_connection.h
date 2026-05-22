#pragma once

#include <string>

// ─────────────────────────────────────────────────────────────
//  ClientConnection
//
//  Represents one connected client as a stateful object.
//  Raw fd integers are too primitive for real systems.
//
//  Currently holds:
//    - socket_fd      the OS socket handle
//    - input_buffer   partial data accumulates here between reads
//    - username       set after client sends their name
//
//  Future additions slot in here without touching Server:
//    - authentication state
//    - room / channel membership
//    - output queue (for backpressure)
//    - heartbeat / ping timer
//    - encryption context
//    - per-client rate limiter
// ─────────────────────────────────────────────────────────────

class ClientConnection {
public:

    explicit ClientConnection(int fd);

    // Disallow copy — each connection owns its fd
    ClientConnection(const ClientConnection&)            = delete;
    ClientConnection& operator=(const ClientConnection&) = delete;

    // Allow move — so we can store in unordered_map
    ClientConnection(ClientConnection&&)            = default;
    ClientConnection& operator=(ClientConnection&&) = default;

    // ── Accessors ────────────────────────────────────
    int         fd()       const { return socket_fd_; }
    std::string username() const { return username_;   }
    bool        has_username()   const;

    // ── Buffer operations ────────────────────────────

    // Append raw bytes received from the socket
    void append_to_buffer(const char* data, int length);

    // Protocol layer reads and drains this buffer
    std::string& buffer() { return input_buffer_; }

    // ── Identity ─────────────────────────────────────
    void set_username(const std::string& name);

    // ── Sending ──────────────────────────────────────

    // Handles partial sends internally — retries until done
    void send_message(const std::string& message);

private:

    int         socket_fd_;
    std::string input_buffer_;
    std::string username_;
};
