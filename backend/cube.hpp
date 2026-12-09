#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace rubik {

enum Face : uint8_t {
    FACE_U = 0,
    FACE_R = 1,
    FACE_F = 2,
    FACE_D = 3,
    FACE_L = 4,
    FACE_B = 5
};

enum Corner : uint8_t {
    URF = 0,
    UFL = 1,
    ULB = 2,
    UBR = 3,
    DFR = 4,
    DLF = 5,
    DBL = 6,
    DRB = 7
};

enum Edge : uint8_t {
    UR = 0,
    UF = 1,
    UL = 2,
    UB = 3,
    DR = 4,
    DF = 5,
    DL = 6,
    DB = 7,
    FR = 8,
    FL = 9,
    BL = 10,
    BR = 11
};

// 18 standard HTM moves:
// 0: U,  1: U2,  2: U'
// 3: R,  4: R2,  5: R'
// 6: F,  7: F2,  8: F'
// 9: D, 10: D2, 11: D'
// 12: L, 13: L2, 14: L'
// 15: B, 16: B2, 17: B'
constexpr int NUM_MOVES = 18;

// Phase 2 allowed move indices in [0..17]:
// U, U2, U', R2, F2, D, D2, D', L2, B2
constexpr std::array<int, 10> PHASE2_MOVES = {0, 1, 2, 4, 7, 9, 10, 11, 13, 16};

inline constexpr const char* MOVE_NAMES[NUM_MOVES] = {
    "U", "U2", "U'",
    "R", "R2", "R'",
    "F", "F2", "F'",
    "D", "D2", "D'",
    "L", "L2", "L'",
    "B", "B2", "B'"
};

// Returns move index [0..17] or -1 if invalid notation.
int parse_move(const std::string& token);

// Parses whitespace-separated move sequence into move indices.
bool parse_moves(const std::string& sequence, std::vector<int>& out_moves, std::string& error);

// Formats move indices to space-separated notation.
std::string format_moves(const std::vector<int>& moves);

// Binomial coefficient C(n, k).
int binomial(int n, int k);

struct CubieCube {
    std::array<uint8_t, 8> cp{};
    std::array<uint8_t, 8> co{};
    std::array<uint8_t, 12> ep{};
    std::array<uint8_t, 12> eo{};

    CubieCube();

    static CubieCube solved();
    static const std::array<CubieCube, NUM_MOVES>& move_cubes();

    CubieCube multiply(const CubieCube& b) const;
    void apply_move(int move_idx);

    bool is_solved() const;

    // 54-char URFDLB facelet string conversion & full validation.
    std::string to_facelets() const;
    static bool from_facelets(const std::string& facelets, CubieCube& out, std::string& error);

    // Phase 1 coordinates
    int get_twist() const;   // 0 .. 2186 (3^7 - 1)
    void set_twist(int twist);

    int get_flip() const;    // 0 .. 2047 (2^11 - 1)
    void set_flip(int flip);

    int get_udslice() const; // 0 .. 494 (C(12, 4) - 1)
    void set_udslice(int udslice);

    // Phase 2 coordinates
    int get_cp_coord() const;         // 0 .. 40319 (8! - 1)
    void set_cp_coord(int coord);

    int get_ep8_coord() const;        // 0 .. 40319 (8! - 1)
    void set_ep8_coord(int coord);

    int get_slice_perm_coord() const; // 0 .. 23 (4! - 1)
    void set_slice_perm_coord(int coord);
};

} // namespace rubik
