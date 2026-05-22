# chat-server

A multi-client TCP chat server written in C++17, built on macOS using **kqueue** for non-blocking, event-driven I/O. Clients connect via any TCP client (`nc` or `telnet`), set a username, and broadcast messages to all connected clients.

## Architecture

Organized into clean, separated layers — each with one responsibility:

| Layer | File | Responsibility |
|---|---|---|
| Application | `server.cpp` | Orchestrates all layers; owns the listening socket, event loop, and client map |
| I/O | `event_loop.cpp` | Wraps `kqueue` entirely — the only file that changes on a Linux port |
| Protocol | `protocol.cpp` | Parses and formats newline-delimited messages; knows nothing about sockets |
| Connection | `client_connection.cpp` | Per-client state: fd, input buffer, username, partial-send handling |
| Entry point | `main.cpp` | Configures and starts the server |

## Features

- Non-blocking, event-driven I/O via `kqueue` — O(1) per event, no fd scanning
- Multiple concurrent clients on a single thread
- Username registration (`/name <username>`)
- Message broadcast to all connected clients except the sender
- Newline-delimited text protocol — testable with `nc` or `telnet`
- Centralized timestamped logging via `Logger`
- AddressSanitizer + UBSan enabled in Debug builds

## Requirements

- macOS (kqueue is a BSD/macOS API)
- CMake ≥ 3.20
- C++17-compatible compiler (Clang or Apple Clang)

## Build

```bash
git clone https://github.com/<your-username>/chat-server.git
cd chat-server

# Debug (default) — includes ASan + UBSan
cmake -B build
cmake --build build

# Release
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Usage

```bash
./build/chat_server
```

In separate terminals:

```bash
# Terminal 2
nc localhost 8080
/name Alice

# Terminal 3
nc localhost 8080
/name Bob
hello everyone        # Alice receives: [Bob] hello everyone
```

### Commands

| Command | Description |
|---|---|
| `/name <username>` | Set or change your display name |
| Any other text | Broadcast to all other clients |

## Project Structure

```
chat-server/
├── CMakeLists.txt
├── include/
│   ├── event_loop.h
│   ├── client_connection.h
│   ├── protocol.h
│   └── server.h
└── src/
    ├── main.cpp
    ├── event_loop.cpp
    ├── client_connection.cpp
    ├── protocol.cpp
    └── server.cpp
```