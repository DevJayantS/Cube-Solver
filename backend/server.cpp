#include "server.hpp"

#include <arpa/inet.h>
#include <cctype>
#include <csignal>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <netinet/in.h>
#include <random>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>

namespace rubik {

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

// Extracts a string field value from a flat JSON object body.
bool extract_json_string(const std::string& json, const std::string& key, std::string& value) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    while (pos != std::string::npos) {
        size_t i = pos + needle.size();
        while (i < json.size() && std::isspace(static_cast<unsigned char>(json[i]))) ++i;
        if (i < json.size() && json[i] == ':') {
            ++i;
            while (i < json.size() && std::isspace(static_cast<unsigned char>(json[i]))) ++i;
            if (i < json.size() && json[i] == '"') {
                ++i;
                std::string res;
                while (i < json.size()) {
                    char c = json[i++];
                    if (c == '"') {
                        value = std::move(res);
                        return true;
                    }
                    if (c == '\\' && i < json.size()) {
                        char esc = json[i++];
                        switch (esc) {
                            case '"':  res += '"';  break;
                            case '\\': res += '\\'; break;
                            case '/':  res += '/';  break;
                            case 'b':  res += '\b'; break;
                            case 'f':  res += '\f'; break;
                            case 'n':  res += '\n'; break;
                            case 'r':  res += '\r'; break;
                            case 't':  res += '\t'; break;
                            default:   res += esc;  break;
                        }
                    } else {
                        res += c;
                    }
                }
                return false;
            }
            return false;
        }
        pos = json.find(needle, pos + needle.size());
    }
    return false;
}

bool extract_json_int(const std::string& json, const std::string& key, int& value) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    size_t i = pos + needle.size();
    while (i < json.size() && std::isspace(static_cast<unsigned char>(json[i]))) ++i;
    if (i >= json.size() || json[i] != ':') return false;
    ++i;
    while (i < json.size() && std::isspace(static_cast<unsigned char>(json[i]))) ++i;
    if (i >= json.size()) return false;
    char* endptr = nullptr;
    long parsed = std::strtol(json.c_str() + i, &endptr, 10);
    if (endptr == json.c_str() + i) return false;
    value = static_cast<int>(parsed);
    return true;
}

std::string moves_to_json_array(const std::vector<int>& moves) {
    std::string out = "[";
    for (size_t i = 0; i < moves.size(); ++i) {
        if (i > 0) out += ',';
        out += '"';
        out += MOVE_NAMES[moves[i]];
        out += '"';
    }
    out += ']';
    return out;
}

std::string content_type_for_path(const std::string& path) {
    auto ends_with = [&](const std::string& suffix) {
        return path.size() >= suffix.size() &&
               path.compare(path.size() - suffix.size(), suffix.size(), suffix) == 0;
    };
    if (ends_with(".html")) return "text/html; charset=utf-8";
    if (ends_with(".css"))  return "text/css; charset=utf-8";
    if (ends_with(".js"))   return "application/javascript; charset=utf-8";
    if (ends_with(".svg"))  return "image/svg+xml";
    if (ends_with(".json")) return "application/json; charset=utf-8";
    return "application/octet-stream";
}

bool read_file(const std::string& filepath, std::string& out) {
    std::ifstream ifs(filepath, std::ios::binary);
    if (!ifs.is_open()) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
}

bool send_all(int fd, const char* data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = ::send(fd, data + sent, len - sent, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}

void send_response(
    int fd,
    int status_code,
    const std::string& status_text,
    const std::string& content_type,
    const std::string& body,
    bool is_api = false
) {
    std::ostringstream hdr;
    hdr << "HTTP/1.1 " << status_code << " " << status_text << "\r\n"
        << "Content-Type: " << content_type << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Connection: close\r\n"
        << "X-Content-Type-Options: nosniff\r\n";
    if (is_api) {
        hdr << "Cache-Control: no-store\r\n"
            << "Access-Control-Allow-Origin: *\r\n"
            << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
            << "Access-Control-Allow-Headers: Content-Type\r\n";
    }
    hdr << "\r\n";

    std::string header_str = hdr.str();
    send_all(fd, header_str.data(), header_str.size());
    if (!body.empty()) {
        send_all(fd, body.data(), body.size());
    }
}

std::string to_lower_ascii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

HttpServer::HttpServer(const KociembaSolver& solver, std::string web_root, int port)
    : solver_(solver), web_root_(std::move(web_root)), port_(port) {}

HttpServer::~HttpServer() {
    stop();
}

void HttpServer::stop() {
    running_ = false;
    if (server_fd_ >= 0) {
        ::close(server_fd_);
        server_fd_ = -1;
    }
}

int HttpServer::run() {
    std::signal(SIGPIPE, SIG_IGN);

    server_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ < 0) {
        std::cerr << "Failed to create socket: " << std::strerror(errno) << "\n";
        return 1;
    }

    int opt = 1;
    ::setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(static_cast<uint16_t>(port_));

    if (::bind(server_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "Failed to bind 127.0.0.1:" << port_ << ": " << std::strerror(errno) << "\n";
        ::close(server_fd_);
        server_fd_ = -1;
        return 1;
    }

    if (::listen(server_fd_, 32) < 0) {
        std::cerr << "Failed to listen: " << std::strerror(errno) << "\n";
        ::close(server_fd_);
        server_fd_ = -1;
        return 1;
    }

    running_ = true;
    std::cout << "Rubik's Cube Solver server listening on http://127.0.0.1:" << port_ << "\n"
              << "Serving frontend from: " << web_root_ << "\n"
              << "Press Ctrl+C to stop.\n";

    while (running_) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        int client_fd = ::accept(server_fd_, reinterpret_cast<sockaddr*>(&client_addr), &client_len);
        if (client_fd < 0) {
            if (errno == EINTR && running_) continue;
            break;
        }
        handle_client(client_fd);
        ::close(client_fd);
    }

    return 0;
}

void HttpServer::handle_client(int client_fd) {
    // Set modest socket timeout so stalled connections do not block the loop
    timeval tv{5, 0};
    ::setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    std::string raw;
    char buf[4096];
    size_t header_end = std::string::npos;

    while (raw.size() < 65536) {
        ssize_t n = ::recv(client_fd, buf, sizeof(buf), 0);
        if (n <= 0) break;
        raw.append(buf, static_cast<size_t>(n));
        header_end = raw.find("\r\n\r\n");
        if (header_end != std::string::npos) break;
    }

    if (header_end == std::string::npos) {
        send_response(client_fd, 400, "Bad Request", "application/json", "{\"ok\":false,\"error\":\"Malformed HTTP request\"}", true);
        return;
    }

    std::string headers = raw.substr(0, header_end);
    std::string body = raw.substr(header_end + 4);

    // Parse request line
    size_t line_end = headers.find("\r\n");
    std::string req_line = (line_end == std::string::npos) ? headers : headers.substr(0, line_end);
    std::istringstream req_iss(req_line);
    std::string method, target, version;
    req_iss >> method >> target >> version;

    // Strip query string if any
    size_t q_pos = target.find('?');
    std::string path = (q_pos == std::string::npos) ? target : target.substr(0, q_pos);

    // Parse Content-Length
    size_t content_length = 0;
    std::istringstream hdr_iss(headers);
    std::string line;
    std::getline(hdr_iss, line); // skip request line
    while (std::getline(hdr_iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string hname = to_lower_ascii(line.substr(0, colon));
            if (hname == "content-length") {
                content_length = static_cast<size_t>(std::strtoul(line.substr(colon + 1).c_str(), nullptr, 10));
                if (content_length > 65536) {
                    send_response(client_fd, 413, "Payload Too Large", "application/json", "{\"ok\":false,\"error\":\"Payload too large\"}", true);
                    return;
                }
            }
        }
    }

    while (body.size() < content_length) {
        ssize_t n = ::recv(client_fd, buf, sizeof(buf), 0);
        if (n <= 0) break;
        body.append(buf, static_cast<size_t>(n));
    }
    if (body.size() > content_length) {
        body.resize(content_length);
    }

    if (method == "OPTIONS") {
        send_response(client_fd, 204, "No Content", "text/plain", "", true);
        return;
    }

    // API routes
    if (method == "GET" && path == "/api/health") {
        std::ostringstream res;
        res << std::fixed << std::setprecision(2)
            << "{\"ok\":true,\"algorithm\":\"Kociemba Two-Phase IDA*\",\"initTimeMs\":"
            << solver_.init_time_ms() << "}";
        send_response(client_fd, 200, "OK", "application/json; charset=utf-8", res.str(), true);
        return;
    }

    if (method == "POST" && path == "/api/solve") {
        std::string facelets;
        if (!extract_json_string(body, "facelets", facelets)) {
            send_response(client_fd, 400, "Bad Request", "application/json; charset=utf-8",
                          "{\"ok\":false,\"error\":\"Missing 'facelets' string field.\"}", true);
            return;
        }
        SolveResult sr = solver_.solve_facelets(facelets);
        if (!sr.ok) {
            std::string err_json = "{\"ok\":false,\"error\":\"" + json_escape(sr.error) + "\"}";
            send_response(client_fd, 400, "Bad Request", "application/json; charset=utf-8", err_json, true);
            return;
        }
        std::ostringstream res;
        res << std::fixed << std::setprecision(2)
            << "{\"ok\":true"
            << ",\"moves\":" << moves_to_json_array(sr.moves)
            << ",\"notation\":\"" << json_escape(sr.notation) << "\""
            << ",\"moveCount\":" << sr.moves.size()
            << ",\"phase1Length\":" << sr.phase1_length
            << ",\"phase2Length\":" << sr.phase2_length
            << ",\"solveTimeMs\":" << sr.solve_time_ms
            << "}";
        send_response(client_fd, 200, "OK", "application/json; charset=utf-8", res.str(), true);
        return;
    }

    if (method == "POST" && path == "/api/scramble") {
        int length = 22;
        extract_json_int(body, "length", length);
        if (length < 1) length = 1;
        if (length > 50) length = 50;

        static thread_local std::mt19937 rng(std::random_device{}());
        CubieCube cube = CubieCube::solved();
        std::vector<int> moves;
        moves.reserve(static_cast<size_t>(length));

        int last_axis = -1;
        int prev_axis = -1;
        for (int i = 0; i < length; ++i) {
            int m = 0;
            while (true) {
                m = static_cast<int>(rng() % NUM_MOVES);
                int axis = m / 3;
                if (axis == last_axis) continue;
                // Avoid U D U / R L R redundant same-slice sandwich
                if (prev_axis == axis && last_axis >= 0 && (axis % 3 == last_axis % 3)) continue;
                break;
            }
            prev_axis = last_axis;
            last_axis = m / 3;
            cube.apply_move(m);
            moves.push_back(m);
        }

        std::ostringstream res;
        res << "{\"ok\":true"
            << ",\"scramble\":\"" << json_escape(format_moves(moves)) << "\""
            << ",\"moves\":" << moves_to_json_array(moves)
            << ",\"facelets\":\"" << cube.to_facelets() << "\""
            << "}";
        send_response(client_fd, 200, "OK", "application/json; charset=utf-8", res.str(), true);
        return;
    }

    if (method == "POST" && path == "/api/apply") {
        std::string facelets;
        CubieCube cube = CubieCube::solved();
        if (extract_json_string(body, "facelets", facelets) && !facelets.empty()) {
            std::string err;
            if (!CubieCube::from_facelets(facelets, cube, err)) {
                send_response(client_fd, 400, "Bad Request", "application/json; charset=utf-8",
                              "{\"ok\":false,\"error\":\"" + json_escape(err) + "\"}", true);
                return;
            }
        }
        std::string moves_str;
        if (!extract_json_string(body, "moves", moves_str)) {
            send_response(client_fd, 400, "Bad Request", "application/json; charset=utf-8",
                          "{\"ok\":false,\"error\":\"Missing 'moves' string field.\"}", true);
            return;
        }
        std::vector<int> parsed;
        std::string err;
        if (!parse_moves(moves_str, parsed, err)) {
            send_response(client_fd, 400, "Bad Request", "application/json; charset=utf-8",
                          "{\"ok\":false,\"error\":\"" + json_escape(err) + "\"}", true);
            return;
        }
        for (int m : parsed) {
            cube.apply_move(m);
        }
        std::ostringstream res;
        res << "{\"ok\":true"
            << ",\"facelets\":\"" << cube.to_facelets() << "\""
            << ",\"solved\":" << (cube.is_solved() ? "true" : "false")
            << "}";
        send_response(client_fd, 200, "OK", "application/json; charset=utf-8", res.str(), true);
        return;
    }

    if (method == "POST" && path == "/api/validate") {
        std::string facelets;
        if (!extract_json_string(body, "facelets", facelets)) {
            send_response(client_fd, 400, "Bad Request", "application/json; charset=utf-8",
                          "{\"ok\":false,\"error\":\"Missing 'facelets' string field.\"}", true);
            return;
        }
        CubieCube cube;
        std::string err;
        if (!CubieCube::from_facelets(facelets, cube, err)) {
            send_response(client_fd, 400, "Bad Request", "application/json; charset=utf-8",
                          "{\"ok\":false,\"error\":\"" + json_escape(err) + "\"}", true);
            return;
        }
        std::ostringstream res;
        res << "{\"ok\":true,\"solved\":" << (cube.is_solved() ? "true" : "false") << "}";
        send_response(client_fd, 200, "OK", "application/json; charset=utf-8", res.str(), true);
        return;
    }

    // Static frontend files
    if (method == "GET") {
        if (path.find("..") != std::string::npos) {
            send_response(client_fd, 403, "Forbidden", "text/plain", "Forbidden");
            return;
        }
        std::string rel = (path == "/" || path.empty()) ? "/index.html" : path;
        std::string full_path = web_root_ + rel;
        std::string content;
        if (!read_file(full_path, content)) {
            send_response(client_fd, 404, "Not Found", "text/plain", "Not Found");
            return;
        }
        send_response(client_fd, 200, "OK", content_type_for_path(rel), content);
        return;
    }

    send_response(client_fd, 405, "Method Not Allowed", "application/json; charset=utf-8",
                  "{\"ok\":false,\"error\":\"Method not allowed\"}", true);
}

} // namespace rubik
