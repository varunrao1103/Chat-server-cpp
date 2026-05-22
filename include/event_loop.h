#pragma once

#include <vector>

// ─────────────────────────────────────────────────────────────
//  EventLoop
//
//  Wraps kqueue (macOS) entirely.
//  The rest of the codebase never touches kqueue directly.
//
//  Responsibilities:
//    - register fds to watch
//    - block until one or more fds are ready
//    - report which fds are ready
//    - remove fds cleanly
//
//  If you ever need to port to Linux, only this file changes.
//  Server, Protocol, ClientConnection are untouched.
// ─────────────────────────────────────────────────────────────

class EventLoop {
public:

    EventLoop();
    ~EventLoop();

    // Disallow copy — kqueue fd is a unique resource
    EventLoop(const EventLoop&)            = delete;
    EventLoop& operator=(const EventLoop&) = delete;

    // Register an fd to watch for read-readiness.
    // Call once per fd — kqueue remembers it permanently.
    void add_fd(int fd);

    // Deregister an fd — call before close().
    void remove_fd(int fd);

    // Block until at least one fd is ready.
    // Returns the list of ready fds.
    // Never returns an empty vector (blocks until something happens).
    std::vector<int> wait_for_events();

private:

    int kq_;   // kqueue file descriptor
};
