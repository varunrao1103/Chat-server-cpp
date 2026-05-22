#include "server.h"

#include <iostream>
#include <stdexcept>

// ─────────────────────────────────────────────────────────────
//  main
//
//  Entry point is intentionally minimal.
//  All logic lives in the appropriate layer.
//
//  Responsibilities here:
//    1. Define configuration
//    2. Construct and start the server
//    3. Handle top-level exceptions
// ─────────────────────────────────────────────────────────────

int main() {

    try {

        Config config;
        config.port    = 8080;
        config.backlog = 10;

        Server server(config);
        server.start();   // blocks forever

    }
    catch (const std::exception& e) {
        std::cerr << "[fatal] " << e.what() << "\n";
        return 1;
    }

    return 0;
}
