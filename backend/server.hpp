#pragma once

#include "solver.hpp"
#include <string>

namespace rubik {

class HttpServer {
public:
    HttpServer(const KociembaSolver& solver, std::string web_root, int port = 8080);
    ~HttpServer();

    // Starts the blocking accept loop. Returns 0 on clean shutdown, non-zero on error.
    int run();
    void stop();

private:
    const KociembaSolver& solver_;
    std::string web_root_;
    int port_;
    int server_fd_ = -1;
    volatile bool running_ = false;

    void handle_client(int client_fd);
};

} // namespace rubik
