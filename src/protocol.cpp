#include "protocol.h"

#include <sstream>

// ─────────────────────────────────────────────────────────────
//  extract_messages
//
//  Protocol: newline-delimited text.
//  TCP is a stream — data arrives in arbitrary chunks.
//  A single recv() may deliver:
//    - half a message          "hel"
//    - exactly one message     "hello\n"
//    - multiple messages       "hello\nworld\n"
//    - mixed                   "hello\nwor"
//
//  Strategy:
//    Scan buffer for '\n' delimiters.
//    Each complete line = one message.
//    Leftover bytes stay in buffer for the next recv().
// ─────────────────────────────────────────────────────────────

std::vector<std::string> Protocol::extract_messages(std::string& buffer) {
    std::vector<std::string> messages;

    std::size_t pos = 0;

    while (true) {
        // Find the next newline
        std::size_t newline = buffer.find('\n', pos);

        if (newline == std::string::npos) {
            // No complete message yet — partial remains in buffer
            break;
        }

        // Extract the line (without the '\n')
        std::string line = buffer.substr(pos, newline - pos);

        // Strip '\r' for Windows clients sending \r\n
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        if (!line.empty()) {
            messages.push_back(line);
        }

        pos = newline + 1;
    }

    // Consume everything we processed from the buffer
    buffer.erase(0, pos);

    return messages;
}

// ─────────────────────────────────────────────────────────────
//  parse
//
//  Classify a raw line into a structured Message.
//  Commands start with '/'.
//
//  Current commands:
//    /name <username>   → set display name
//
//  Everything else → Chat message
// ─────────────────────────────────────────────────────────────

Message Protocol::parse(const std::string& raw_line,
                        const std::string& sender_username) {
    Message msg;
    msg.sender_username = sender_username;

    if (raw_line.rfind("/name ", 0) == 0) {
        // "/name Alice" → set username to "Alice"
        msg.type    = Message::Type::SetUsername;
        msg.content = raw_line.substr(6); // skip "/name "
    }
    else if (!raw_line.empty() && raw_line[0] == '/') {
        msg.type    = Message::Type::Unknown;
        msg.content = raw_line;
    }
    else {
        msg.type    = Message::Type::Chat;
        msg.content = raw_line;
    }

    return msg;
}

// ─────────────────────────────────────────────────────────────
//  Formatting helpers
//
//  All message formatting lives here.
//  Server.cpp never builds strings — it asks Protocol to do it.
//  To change the wire format, only this file changes.
// ─────────────────────────────────────────────────────────────

std::string Protocol::format_chat(const std::string& username,
                                  const std::string& text) {
    return "[" + username + "] " + text + "\n";
}

std::string Protocol::format_server(const std::string& text) {
    return "[server] " + text + "\n";
}

std::string Protocol::username_prompt() {
    return "[server] Welcome! Please set your username with: /name <username>\n";
}
