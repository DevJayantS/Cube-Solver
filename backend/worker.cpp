#include "cube.hpp"
#include "solver.hpp"

#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

std::string moves_to_json_array(const std::vector<int>& moves) {
    std::string out = "[";
    for (size_t i = 0; i < moves.size(); ++i) {
        if (i > 0) out += ',';
        out += '"';
        out += rubik::MOVE_NAMES[moves[i]];
        out += '"';
    }
    out += ']';
    return out;
}

} // namespace

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    rubik::KociembaSolver solver;
    std::mt19937 rng(std::random_device{}());

    std::string line;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) continue;

        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "HEALTH") {
            std::cout << std::fixed << std::setprecision(2)
                      << "{\"ok\":true,\"algorithm\":\"Kociemba Two-Phase IDA*\",\"initTimeMs\":"
                      << solver.init_time_ms() << "}\n"
                      << std::flush;
        } else if (cmd == "SOLVE") {
            std::string facelets;
            iss >> facelets;
            rubik::SolveResult sr = solver.solve_facelets(facelets);
            if (!sr.ok) {
                std::cout << "{\"ok\":false,\"error\":\"" << json_escape(sr.error) << "\"}\n" << std::flush;
            } else {
                std::cout << std::fixed << std::setprecision(2)
                          << "{\"ok\":true"
                          << ",\"moves\":" << moves_to_json_array(sr.moves)
                          << ",\"notation\":\"" << json_escape(sr.notation) << "\""
                          << ",\"moveCount\":" << sr.moves.size()
                          << ",\"phase1Length\":" << sr.phase1_length
                          << ",\"phase2Length\":" << sr.phase2_length
                          << ",\"solveTimeMs\":" << sr.solve_time_ms
                          << "}\n"
                          << std::flush;
            }
        } else if (cmd == "SCRAMBLE") {
            int length = 22;
            if (iss >> length) {
                if (length < 1) length = 1;
                if (length > 50) length = 50;
            }
            rubik::CubieCube cube = rubik::CubieCube::solved();
            std::vector<int> moves;
            moves.reserve(static_cast<size_t>(length));

            int last_axis = -1;
            int prev_axis = -1;
            for (int i = 0; i < length; ++i) {
                int m = 0;
                while (true) {
                    m = static_cast<int>(rng() % rubik::NUM_MOVES);
                    int axis = m / 3;
                    if (axis == last_axis) continue;
                    if (prev_axis == axis && last_axis >= 0 && (axis % 3 == last_axis % 3)) continue;
                    break;
                }
                prev_axis = last_axis;
                last_axis = m / 3;
                cube.apply_move(m);
                moves.push_back(m);
            }

            std::cout << "{\"ok\":true"
                      << ",\"scramble\":\"" << json_escape(rubik::format_moves(moves)) << "\""
                      << ",\"moves\":" << moves_to_json_array(moves)
                      << ",\"facelets\":\"" << cube.to_facelets() << "\""
                      << "}\n"
                      << std::flush;
        } else if (cmd == "APPLY") {
            std::string facelets;
            iss >> facelets;
            rubik::CubieCube cube = rubik::CubieCube::solved();
            std::string err;
            if (!facelets.empty() && facelets != "-") {
                if (!rubik::CubieCube::from_facelets(facelets, cube, err)) {
                    std::cout << "{\"ok\":false,\"error\":\"" << json_escape(err) << "\"}\n" << std::flush;
                    continue;
                }
            }
            std::string rest;
            std::getline(iss, rest);
            std::vector<int> parsed;
            if (!rubik::parse_moves(rest, parsed, err)) {
                std::cout << "{\"ok\":false,\"error\":\"" << json_escape(err) << "\"}\n" << std::flush;
                continue;
            }
            for (int m : parsed) cube.apply_move(m);
            std::cout << "{\"ok\":true"
                      << ",\"facelets\":\"" << cube.to_facelets() << "\""
                      << ",\"solved\":" << (cube.is_solved() ? "true" : "false")
                      << "}\n"
                      << std::flush;
        } else if (cmd == "VALIDATE") {
            std::string facelets;
            iss >> facelets;
            rubik::CubieCube cube;
            std::string err;
            if (!rubik::CubieCube::from_facelets(facelets, cube, err)) {
                std::cout << "{\"ok\":false,\"error\":\"" << json_escape(err) << "\"}\n" << std::flush;
            } else {
                std::cout << "{\"ok\":true,\"solved\":" << (cube.is_solved() ? "true" : "false") << "}\n"
                          << std::flush;
            }
        } else {
            std::cout << "{\"ok\":false,\"error\":\"Unknown worker command\"}\n" << std::flush;
        }
    }

    return 0;
}
