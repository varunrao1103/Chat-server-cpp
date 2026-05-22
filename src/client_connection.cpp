#include "client_connection.h"

#include <sys/socket.h>
#include <cerrno>
#include <cstring>
#include <iostream>

// ─────────────────────────────────────────────────────────────
//  Constructor
// ─────────────────────────────────────────────────────────────

ClientConnection::ClientConnection(int fd)
    : socket_fd_(fd)
    , input_buffer_("")
    , username_("")
{}

// ─────────────────────────────────────────────────────────────
//  Buffer
// ─────────────────────────────────────────────────────────────

void ClientConnection::append_to_buffer(const char* data, int length) {
    // Accumulate raw bytes. Protocol layer will parse complete
    // messages out of this buffer when it's ready.
    input_buffer_.append(data, length);
}

// ─────────────────────────────────────────────────────────────
//  Identity
// ─────────────────────────────────────────────────────────────

bool ClientConnection::has_username() const {
    return !username_.empty();
}

void ClientConnection::set_username(const std::string& name) {
    username_ = name;
}

// ─────────────────────────────────────────────────────────────
//  send_message
//
//  Handles partial sends internally.
//  send() may not deliver all bytes in one call — the kernel's
//  send buffer might be full. We retry until everything is sent.
//
//  Caller just says "send this" — doesn't worry about partials.
// ─────────────────────────────────────────────────────────────

void ClientConnection::send_message(const std::string& message) {
    int total_sent = 0;
    int remaining  = static_cast<int>(message.size());

    while (remaining > 0) {
        int sent = send(socket_fd_,
                        message.c_str() + total_sent,
                        remaining,
                        0);

        if (sent == -1) {
            if (errno == EWOULDBLOCK || errno == EAGAIN) {
                // Send buffer temporarily full — retry
                continue;
            }
            std::cerr << "[client_connection] send() error on fd="
                      << socket_fd_ << ": " << strerror(errno) << "\n";
            return;
        }

        total_sent += sent;
        remaining  -= sent;
    }
}
