#pragma once

#include <string>
#include <vector>

// ─────────────────────────────────────────────────────────────
//  Protocol
//
//  Understands the message format. Knows nothing about sockets.
//
//  Current protocol: newline-delimited text messages.
//    "hello world\n"       → one message: "hello world"
//    "hi\nhow are"         → one message "hi", partial "how are"
//    "/name Alice\n"       → username command
//
//  The separation matters:
//    Socket layer  → moves raw bytes
//    Protocol layer → interprets what those bytes mean
//
//  To swap to a binary protocol, length-prefixed frames, or
//  WebSocket framing later — only this file changes.
// ─────────────────────────────────────────────────────────────

// A parsed message ready for the application layer
struct Message {

    enum class Type {
        Chat,           // regular chat message
        SetUsername,    // /name <username>
        Unknown         // unrecognized command
    };

    Type        type;
    std::string sender_username;
    std::string content;        // chat text or the username being set
};

class Protocol {
public:

    // ── Parsing ──────────────────────────────────────

    // Extract all complete messages from the buffer.
    // Consumes them from the front of stream_buffer.
    // Partial messages remain in stream_buffer for the next read.
    //
    // Example:
    //   buffer = "hello\nworld\npartia"
    //   returns {"hello", "world"}, buffer = "partia"
    static std::vector<std::string> extract_messages(std::string& stream_buffer);

    // Parse a raw line into a structured Message
    static Message parse(const std::string& raw_line,
                         const std::string& sender_username);

    // ── Formatting ───────────────────────────────────

    // Format a chat message for broadcast
    // e.g.  "[Alice] hello everyone\n"
    static std::string format_chat(const std::string& username,
                                   const std::string& text);

    // Format a server notification
    // e.g.  "[server] Alice has joined\n"
    static std::string format_server(const std::string& text);

    // Prompt sent to new connections asking for their name
    static std::string username_prompt();
};
