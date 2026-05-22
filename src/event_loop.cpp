#include "event_loop.h"

#include <sys/event.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdexcept>
#include <cerrno>
#include <cstring>
#include <iostream>

// ── Maximum events to receive per kevent() call ──────────────
static constexpr int MAX_EVENTS = 64;

// ─────────────────────────────────────────────────────────────
//  Constructor / Destructor
// ─────────────────────────────────────────────────────────────

EventLoop::EventLoop() {
    kq_ = kqueue();
    if (kq_ == -1) {
        throw std::runtime_error(
            std::string("kqueue() failed: ") + strerror(errno)
        );
    }
}

EventLoop::~EventLoop() {
    // Closing kq_ automatically deregisters all watched fds
    if (kq_ != -1) {
        close(kq_);
    }
}

// ─────────────────────────────────────────────────────────────
//  add_fd
//
//  Register an fd with kqueue for read-readiness.
//  Called once per fd — kqueue remembers it permanently.
//  You never re-register in a loop (unlike select's fd_set).
// ─────────────────────────────────────────────────────────────

void EventLoop::add_fd(int fd) {
    struct kevent change;

    EV_SET(&change,
           fd,            // which fd
           EVFILT_READ,   // fire when data is readable
           EV_ADD,        // add to kqueue
           0,             // no filter flags
           0,             // no filter data
           nullptr);      // no user data (udata)

    if (kevent(kq_, &change, 1, nullptr, 0, nullptr) == -1) {
        throw std::runtime_error(
            std::string("kevent EV_ADD failed for fd=")
            + std::to_string(fd) + ": " + strerror(errno)
        );
    }
}

// ─────────────────────────────────────────────────────────────
//  remove_fd
//
//  Explicitly deregister before close().
//  Closing an fd auto-removes it from kqueue too,
//  but explicit removal is cleaner and avoids edge cases.
// ─────────────────────────────────────────────────────────────

void EventLoop::remove_fd(int fd) {
    struct kevent change;

    EV_SET(&change,
           fd,
           EVFILT_READ,
           EV_DELETE,     // remove from kqueue
           0,
           0,
           nullptr);

    // Ignore errors here — fd may already be closed
    kevent(kq_, &change, 1, nullptr, 0, nullptr);
}

// ─────────────────────────────────────────────────────────────
//  wait_for_events
//
//  Block until at least one registered fd is ready.
//  Returns ONLY the fds that are actually ready — no scanning.
//
//  This is the core advantage over select():
//    select() → you scan all fds to find who's ready
//    kqueue   → kernel tells you exactly who's ready
// ─────────────────────────────────────────────────────────────

std::vector<int> EventLoop::wait_for_events() {
    struct kevent events[MAX_EVENTS];

    int event_count = kevent(kq_,
                             nullptr,     // no new registrations
                             0,
                             events,      // output buffer
                             MAX_EVENTS,  // max events to receive
                             nullptr);    // no timeout — block forever

    if (event_count == -1) {
        if (errno == EINTR) {
            // Interrupted by a signal — not an error
            return {};
        }
        throw std::runtime_error(
            std::string("kevent wait failed: ") + strerror(errno)
        );
    }

    std::vector<int> ready_fds;
    ready_fds.reserve(event_count);

    for (int i = 0; i < event_count; i++) {

        // Skip fds that had kernel-reported errors
        if (events[i].flags & EV_ERROR) {
            std::cerr << "[event_loop] EV_ERROR on fd="
                      << events[i].ident << "\n";
            continue;
        }

        ready_fds.push_back(static_cast<int>(events[i].ident));
    }

    return ready_fds;
}
