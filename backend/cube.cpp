#include "cube.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace rubik {

namespace {

constexpr char FACE_CHARS[6] = {'U', 'R', 'F', 'D', 'L', 'B'};

constexpr std::array<std::array<int, 3>, 8> CORNER_FACELETS = {{
    {8, 9, 20},   // URF
    {6, 18, 38},  // UFL
    {0, 36, 47},  // ULB
    {2, 45, 11},  // UBR
    {29, 26, 15}, // DFR
    {27, 44, 24}, // DLF
    {33, 53, 42}, // DBL
    {35, 17, 51}  // DRB
}};

constexpr std::array<std::array<char, 3>, 8> CORNER_COLORS = {{
    {'U', 'R', 'F'}, // URF
    {'U', 'F', 'L'}, // UFL
    {'U', 'L', 'B'}, // ULB
    {'U', 'B', 'R'}, // UBR
    {'D', 'F', 'R'}, // DFR
    {'D', 'L', 'F'}, // DLF
    {'D', 'B', 'L'}, // DBL
    {'D', 'R', 'B'}  // DRB
}};

constexpr std::array<std::array<int, 2>, 12> EDGE_FACELETS = {{
    {5, 10},  // UR
    {7, 19},  // UF
    {3, 37},  // UL
    {1, 46},  // UB
    {32, 16}, // DR
    {28, 25}, // DF
    {30, 43}, // DL
    {34, 52}, // DB
    {23, 12}, // FR
    {21, 41}, // FL
    {50, 39}, // BL
    {48, 14}  // BR
}};

constexpr std::array<std::array<char, 2>, 12> EDGE_COLORS = {{
    {'U', 'R'}, // UR
    {'U', 'F'}, // UF
    {'U', 'L'}, // UL
    {'U', 'B'}, // UB
    {'D', 'R'}, // DR
    {'D', 'F'}, // DF
    {'D', 'L'}, // DL
    {'D', 'B'}, // DB
    {'F', 'R'}, // FR
    {'F', 'L'}, // FL
    {'B', 'L'}, // BL
    {'B', 'R'}  // BR
}};

constexpr std::array<int, 6> CENTER_FACELETS = {4, 13, 22, 31, 40, 49};

int permutation_parity(const uint8_t* perm, int n) {
    int inversions = 0;
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            if (perm[i] > perm[j]) {
                ++inversions;
            }
        }
    }
    return inversions & 1;
}

template <size_t N>
int lehmer_encode(const std::array<uint8_t, N>& perm, uint8_t offset = 0) {
    int coord = 0;
    for (size_t i = 0; i < N; ++i) {
        int val = static_cast<int>(perm[i]) - offset;
        int smaller_after = 0;
        for (size_t j = i + 1; j < N; ++j) {
            if (static_cast<int>(perm[j]) - offset < val) {
                ++smaller_after;
            }
        }
        coord = coord * static_cast<int>(N - i) + smaller_after;
    }
    return coord;
}

template <size_t N>
void lehmer_decode(int coord, std::array<uint8_t, N>& out, uint8_t offset = 0) {
    std::array<int, N> lehmer{};
    for (int i = static_cast<int>(N) - 1; i >= 0; --i) {
        int base = static_cast<int>(N) - i;
        lehmer[i] = coord % base;
        coord /= base;
    }
    std::array<bool, N> used{};
    for (size_t i = 0; i < N; ++i) {
        int count = lehmer[i];
        int val = 0;
        while (true) {
            if (!used[val]) {
                if (count == 0) break;
                --count;
            }
            ++val;
        }
        used[val] = true;
        out[i] = static_cast<uint8_t>(val + offset);
    }
}

CubieCube make_basic_move(int face) {
    CubieCube c;
    switch (face) {
        case FACE_U:
            c.cp = {UBR, URF, UFL, ULB, DFR, DLF, DBL, DRB};
            c.co = {0, 0, 0, 0, 0, 0, 0, 0};
            c.ep = {UB, UR, UF, UL, DR, DF, DL, DB, FR, FL, BL, BR};
            c.eo = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
            break;
        case FACE_R:
            c.cp = {DFR, UFL, ULB, URF, DRB, DLF, DBL, UBR};
            c.co = {2, 0, 0, 1, 1, 0, 0, 2};
            c.ep = {FR, UF, UL, UB, BR, DF, DL, DB, DR, FL, BL, UR};
            c.eo = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
            break;
        case FACE_F:
            c.cp = {UFL, DLF, ULB, UBR, URF, DFR, DBL, DRB};
            c.co = {1, 2, 0, 0, 2, 1, 0, 0};
            c.ep = {UR, FL, UL, UB, DR, FR, DL, DB, UF, DF, BL, BR};
            c.eo = {0, 1, 0, 0, 0, 1, 0, 0, 1, 1, 0, 0};
            break;
        case FACE_D:
            c.cp = {URF, UFL, ULB, UBR, DLF, DBL, DRB, DFR};
            c.co = {0, 0, 0, 0, 0, 0, 0, 0};
            c.ep = {UR, UF, UL, UB, DF, DL, DB, DR, FR, FL, BL, BR};
            c.eo = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
            break;
        case FACE_L:
            c.cp = {URF, ULB, DBL, UBR, DFR, UFL, DLF, DRB};
            c.co = {0, 1, 2, 0, 0, 2, 1, 0};
            c.ep = {UR, UF, BL, UB, DR, DF, FL, DB, FR, UL, DL, BR};
            c.eo = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
            break;
        case FACE_B:
            c.cp = {URF, UFL, UBR, DRB, DFR, DLF, ULB, DBL};
            c.co = {0, 0, 1, 2, 0, 0, 2, 1};
            c.ep = {UR, UF, UL, BR, DR, DF, DL, BL, FR, FL, UB, DB};
            c.eo = {0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 1};
            break;
    }
    return c;
}

} // namespace

int binomial(int n, int k) {
    if (n < k || k < 0) return 0;
    if (k > n - k) k = n - k;
    int res = 1;
    for (int i = 0; i < k; ++i) {
        res = res * (n - i) / (i + 1);
    }
    return res;
}

int parse_move(const std::string& token) {
    if (token.empty() || token.size() > 2) return -1;
    char f = static_cast<char>(std::toupper(static_cast<unsigned char>(token[0])));
    int axis = -1;
    for (int i = 0; i < 6; ++i) {
        if (FACE_CHARS[i] == f) {
            axis = i;
            break;
        }
    }
    if (axis < 0) return -1;
    if (token.size() == 1) return axis * 3;
    if (token[1] == '2') return axis * 3 + 1;
    if (token[1] == '\'' || token[1] == '3') return axis * 3 + 2;
    return -1;
}

bool parse_moves(const std::string& sequence, std::vector<int>& out_moves, std::string& error) {
    out_moves.clear();
    std::istringstream iss(sequence);
    std::string tok;
    while (iss >> tok) {
        int m = parse_move(tok);
        if (m < 0) {
            error = "Invalid move notation: '" + tok + "'";
            return false;
        }
        out_moves.push_back(m);
    }
    return true;
}

std::string format_moves(const std::vector<int>& moves) {
    std::string out;
    for (size_t i = 0; i < moves.size(); ++i) {
        if (i > 0) out += ' ';
        out += MOVE_NAMES[moves[i]];
    }
    return out;
}

CubieCube::CubieCube() {
    for (uint8_t i = 0; i < 8; ++i) {
        cp[i] = i;
        co[i] = 0;
    }
    for (uint8_t i = 0; i < 12; ++i) {
        ep[i] = i;
        eo[i] = 0;
    }
}

CubieCube CubieCube::solved() {
    return CubieCube{};
}

const std::array<CubieCube, NUM_MOVES>& CubieCube::move_cubes() {
    static const std::array<CubieCube, NUM_MOVES> cubes = []() {
        std::array<CubieCube, NUM_MOVES> arr{};
        for (int face = 0; face < 6; ++face) {
            CubieCube base = make_basic_move(face);
            CubieCube sq = base.multiply(base);
            CubieCube prime = sq.multiply(base);
            arr[face * 3 + 0] = base;
            arr[face * 3 + 1] = sq;
            arr[face * 3 + 2] = prime;
        }
        return arr;
    }();
    return cubes;
}

CubieCube CubieCube::multiply(const CubieCube& b) const {
    CubieCube res;
    for (int i = 0; i < 8; ++i) {
        res.cp[i] = cp[b.cp[i]];
        res.co[i] = static_cast<uint8_t>((co[b.cp[i]] + b.co[i]) % 3);
    }
    for (int i = 0; i < 12; ++i) {
        res.ep[i] = ep[b.ep[i]];
        res.eo[i] = static_cast<uint8_t>(eo[b.ep[i]] ^ b.eo[i]);
    }
    return res;
}

void CubieCube::apply_move(int move_idx) {
    *this = multiply(move_cubes()[move_idx]);
}

bool CubieCube::is_solved() const {
    for (uint8_t i = 0; i < 8; ++i) {
        if (cp[i] != i || co[i] != 0) return false;
    }
    for (uint8_t i = 0; i < 12; ++i) {
        if (ep[i] != i || eo[i] != 0) return false;
    }
    return true;
}

std::string CubieCube::to_facelets() const {
    std::string f(54, ' ');
    for (int face = 0; face < 6; ++face) {
        f[CENTER_FACELETS[face]] = FACE_CHARS[face];
    }
    for (int i = 0; i < 8; ++i) {
        uint8_t c = cp[i];
        uint8_t ori = co[i];
        for (int k = 0; k < 3; ++k) {
            f[CORNER_FACELETS[i][k]] = CORNER_COLORS[c][(k - ori + 3) % 3];
        }
    }
    for (int i = 0; i < 12; ++i) {
        uint8_t e = ep[i];
        uint8_t ori = eo[i];
        f[EDGE_FACELETS[i][0]] = EDGE_COLORS[e][ori];
        f[EDGE_FACELETS[i][1]] = EDGE_COLORS[e][1 - ori];
    }
    return f;
}

bool CubieCube::from_facelets(const std::string& facelets, CubieCube& out, std::string& error) {
    if (facelets.size() != 54) {
        error = "Facelet string must be exactly 54 characters long (got " + std::to_string(facelets.size()) + ").";
        return false;
    }

    std::array<int, 6> counts{};
    for (size_t i = 0; i < 54; ++i) {
        char ch = facelets[i];
        int face_idx = -1;
        for (int f = 0; f < 6; ++f) {
            if (FACE_CHARS[f] == ch) {
                face_idx = f;
                break;
            }
        }
        if (face_idx < 0) {
            error = std::string("Invalid sticker character '") + ch + "' at index " + std::to_string(i) + ". Expected U, R, F, D, L, or B.";
            return false;
        }
        counts[face_idx]++;
    }

    for (int f = 0; f < 6; ++f) {
        if (counts[f] != 9) {
            error = std::string("Color ") + FACE_CHARS[f] + " appears " + std::to_string(counts[f]) + " times; expected exactly 9.";
            return false;
        }
    }

    for (int f = 0; f < 6; ++f) {
        if (facelets[CENTER_FACELETS[f]] != FACE_CHARS[f]) {
            error = std::string("Center sticker of face ") + FACE_CHARS[f] + " must match face " + FACE_CHARS[f] + ".";
            return false;
        }
    }

    CubieCube cc;
    std::array<bool, 8> seen_corners{};
    int twist_sum = 0;

    for (int i = 0; i < 8; ++i) {
        int ori = -1;
        for (int k = 0; k < 3; ++k) {
            char ch = facelets[CORNER_FACELETS[i][k]];
            if (ch == 'U' || ch == 'D') {
                ori = k;
                break;
            }
        }
        if (ori < 0) {
            error = "A corner piece is missing a U or D facelet (check corner stickers).";
            return false;
        }
        char c0 = facelets[CORNER_FACELETS[i][ori]];
        char c1 = facelets[CORNER_FACELETS[i][(ori + 1) % 3]];
        char c2 = facelets[CORNER_FACELETS[i][(ori + 2) % 3]];

        int matched_corner = -1;
        for (int c = 0; c < 8; ++c) {
            if (CORNER_COLORS[c][0] == c0 &&
                CORNER_COLORS[c][1] == c1 &&
                CORNER_COLORS[c][2] == c2) {
                matched_corner = c;
                break;
            }
        }
        if (matched_corner < 0) {
            error = std::string("Invalid corner sticker combination (") + c0 + c1 + c2 + "). Check corner colors.";
            return false;
        }
        if (seen_corners[matched_corner]) {
            error = "Duplicate corner piece detected. Each corner must appear once.";
            return false;
        }
        seen_corners[matched_corner] = true;
        cc.cp[i] = static_cast<uint8_t>(matched_corner);
        cc.co[i] = static_cast<uint8_t>(ori);
        twist_sum += ori;
    }

    if (twist_sum % 3 != 0) {
        error = "Invalid corner twist (orientation sum mod 3 != 0). Rotate one corner sticker to fix.";
        return false;
    }

    std::array<bool, 12> seen_edges{};
    int flip_sum = 0;

    for (int i = 0; i < 12; ++i) {
        char e0 = facelets[EDGE_FACELETS[i][0]];
        char e1 = facelets[EDGE_FACELETS[i][1]];
        int matched_edge = -1;
        int matched_ori = -1;

        for (int e = 0; e < 12; ++e) {
            if (EDGE_COLORS[e][0] == e0 && EDGE_COLORS[e][1] == e1) {
                matched_edge = e;
                matched_ori = 0;
                break;
            }
            if (EDGE_COLORS[e][0] == e1 && EDGE_COLORS[e][1] == e0) {
                matched_edge = e;
                matched_ori = 1;
                break;
            }
        }
        if (matched_edge < 0) {
            error = std::string("Invalid edge sticker pair (") + e0 + e1 + "). Check edge colors.";
            return false;
        }
        if (seen_edges[matched_edge]) {
            error = "Duplicate edge piece detected. Each edge must appear once.";
            return false;
        }
        seen_edges[matched_edge] = true;
        cc.ep[i] = static_cast<uint8_t>(matched_edge);
        cc.eo[i] = static_cast<uint8_t>(matched_ori);
        flip_sum += matched_ori;
    }

    if (flip_sum % 2 != 0) {
        error = "Invalid edge flip (orientation sum mod 2 != 0). Flip one edge to fix.";
        return false;
    }

    if (permutation_parity(cc.cp.data(), 8) != permutation_parity(cc.ep.data(), 12)) {
        error = "Parity error: corner and edge permutation parities do not match. Swap two corners or two edges.";
        return false;
    }

    out = cc;
    return true;
}

int CubieCube::get_twist() const {
    int ret = 0;
    for (int i = 0; i < 7; ++i) {
        ret = ret * 3 + co[i];
    }
    return ret;
}

void CubieCube::set_twist(int twist) {
    int sum = 0;
    for (int i = 6; i >= 0; --i) {
        co[i] = static_cast<uint8_t>(twist % 3);
        sum += co[i];
        twist /= 3;
    }
    co[7] = static_cast<uint8_t>((3 - (sum % 3)) % 3);
}

int CubieCube::get_flip() const {
    int ret = 0;
    for (int i = 0; i < 11; ++i) {
        ret = (ret << 1) | eo[i];
    }
    return ret;
}

void CubieCube::set_flip(int flip) {
    int sum = 0;
    for (int i = 10; i >= 0; --i) {
        eo[i] = static_cast<uint8_t>(flip & 1);
        sum ^= eo[i];
        flip >>= 1;
    }
    eo[11] = static_cast<uint8_t>(sum);
}

int CubieCube::get_udslice() const {
    int s = 0;
    int k = -1;
    for (int j = 0; j < 12; ++j) {
        if (ep[j] >= FR) {
            ++k;
        } else if (k >= 0) {
            s += binomial(j, k);
        }
    }
    return s;
}

void CubieCube::set_udslice(int udslice) {
    int x = udslice;
    int k = 3;
    uint8_t slice_edge = FR;
    uint8_t other_edge = UR;
    for (int j = 11; j >= 0; --j) {
        if (k >= 0 && x >= binomial(j, k)) {
            x -= binomial(j, k);
            ep[j] = other_edge++;
        } else if (k >= 0) {
            ep[j] = slice_edge++;
            --k;
        } else {
            ep[j] = other_edge++;
        }
    }
}

int CubieCube::get_cp_coord() const {
    return lehmer_encode(cp);
}

void CubieCube::set_cp_coord(int coord) {
    lehmer_decode(coord, cp);
}

int CubieCube::get_ep8_coord() const {
    std::array<uint8_t, 8> ud_edges{};
    for (int i = 0; i < 8; ++i) {
        ud_edges[i] = ep[i];
    }
    return lehmer_encode(ud_edges);
}

void CubieCube::set_ep8_coord(int coord) {
    std::array<uint8_t, 8> ud_edges{};
    lehmer_decode(coord, ud_edges);
    for (int i = 0; i < 8; ++i) {
        ep[i] = ud_edges[i];
    }
}

int CubieCube::get_slice_perm_coord() const {
    std::array<uint8_t, 4> slice_edges{};
    for (int i = 0; i < 4; ++i) {
        slice_edges[i] = ep[FR + i];
    }
    return lehmer_encode(slice_edges, FR);
}

void CubieCube::set_slice_perm_coord(int coord) {
    std::array<uint8_t, 4> slice_edges{};
    lehmer_decode(coord, slice_edges, FR);
    for (int i = 0; i < 4; ++i) {
        ep[FR + i] = slice_edges[i];
    }
}

} // namespace rubik
