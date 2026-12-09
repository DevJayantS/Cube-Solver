#include "cube.hpp"
#include "server.hpp"
#include "solver.hpp"

#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {
rubik::HttpServer* g_server = nullptr;

void handle_signal(int) {
    if (g_server) {
        g_server->stop();
    }
}

void print_usage(const char* prog) {
    std::cout << "Usage: " << prog << " [options]\n"
              << "Options:\n"
              << "  --port <N>         HTTP server port (default: 8080)\n"
              << "  --web <dir>        Frontend static files directory (default: frontend)\n"
              << "  --solve <facelets> Solve a 54-char URFDLB facelet string via CLI\n"
              << "  --moves <seq>      Apply move sequence to solved cube and solve via CLI\n"
              << "  --help             Show this help message\n";
}
} // namespace

int main(int argc, char** argv) {
    int port = 8080;
    std::string web_root = "frontend";
    std::string cli_facelets;
    std::string cli_moves;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            print_usage(argv[0]);
            return 0;
        } else if (arg == "--port" && i + 1 < argc) {
            port = std::atoi(argv[++i]);
        } else if (arg == "--web" && i + 1 < argc) {
            web_root = argv[++i];
        } else if (arg == "--solve" && i + 1 < argc) {
            cli_facelets = argv[++i];
        } else if (arg == "--moves" && i + 1 < argc) {
            cli_moves = argv[++i];
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            print_usage(argv[0]);
            return 1;
        }
    }

    std::cout << "Initializing Kociemba Two-Phase solver tables...\n";
    rubik::KociembaSolver solver;
    std::cout << "Solver ready (" << solver.init_time_ms() << " ms).\n";

    if (!cli_moves.empty()) {
        std::vector<int> parsed;
        std::string err;
        if (!rubik::parse_moves(cli_moves, parsed, err)) {
            std::cerr << "Error: " << err << "\n";
            return 1;
        }
        rubik::CubieCube cube = rubik::CubieCube::solved();
        for (int m : parsed) cube.apply_move(m);
        cli_facelets = cube.to_facelets();
    }

    if (!cli_facelets.empty()) {
        rubik::SolveResult sr = solver.solve_facelets(cli_facelets);
        if (!sr.ok) {
            std::cerr << "Invalid cube: " << sr.error << "\n";
            return 1;
        }
        std::cout << "Solution (" << sr.moves.size() << " moves, "
                  << sr.solve_time_ms << " ms): "
                  << (sr.notation.empty() ? "(already solved)" : sr.notation) << "\n";
        return 0;
    }

    rubik::HttpServer server(solver, web_root, port);
    g_server = &server;
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    return server.run();
}
