#pragma once

#include "cube.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace rubik {

struct SolveResult {
    bool ok = false;
    std::vector<int> moves;
    std::string notation;
    int phase1_length = 0;
    int phase2_length = 0;
    double solve_time_ms = 0.0;
    std::string error;
};

class KociembaSolver {
public:
    static constexpr int N_TWIST = 2187;
    static constexpr int N_FLIP = 2048;
    static constexpr int N_UDSLICE = 495;
    static constexpr int N_CP = 40320;
    static constexpr int N_EP8 = 40320;
    static constexpr int N_SLICE_PERM = 24;

    KociembaSolver();

    double init_time_ms() const { return init_time_ms_; }

    // Solves the given CubieCube.
    // target_length: stop improving once a solution <= target_length is found (default 20).
    // max_extra_ms: after finding the first solution, spend at most this many ms looking for shorter ones.
    SolveResult solve(const CubieCube& cube, int target_length = 20, double max_extra_ms = 120.0) const;

    // Convenience overload validating a 54-char URFDLB facelet string first.
    SolveResult solve_facelets(const std::string& facelets, int target_length = 20, double max_extra_ms = 120.0) const;

private:
    double init_time_ms_ = 0.0;

    // Move tables
    std::vector<uint16_t> twist_move_;      // N_TWIST * 18
    std::vector<uint16_t> flip_move_;       // N_FLIP * 18
    std::vector<uint16_t> udslice_move_;    // N_UDSLICE * 18
    std::vector<uint16_t> cp_move_;         // N_CP * 10
    std::vector<uint16_t> ep8_move_;        // N_EP8 * 10
    std::vector<uint8_t>  slice_perm_move_; // N_SLICE_PERM * 10

    // Pruning tables
    std::vector<uint8_t> prune_twist_slice_; // N_TWIST * N_UDSLICE
    std::vector<uint8_t> prune_flip_slice_;  // N_FLIP * N_UDSLICE
    std::vector<uint8_t> prune_cp_slice_;    // N_CP * N_SLICE_PERM
    std::vector<uint8_t> prune_ep8_slice_;   // N_EP8 * N_SLICE_PERM

    void init_move_tables();
    void init_pruning_tables();

    static bool is_phase2_move(int move_idx);
    static bool skip_axis(int axis, int last_axis);
};

} // namespace rubik
