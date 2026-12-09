#include "solver.hpp"

#include <algorithm>
#include <chrono>

namespace rubik {

namespace {

template <typename Fn>
void build_bfs_pruning(
    int num_states,
    int num_moves,
    std::vector<uint8_t>& table,
    Fn&& step_fn
) {
    table.assign(static_cast<size_t>(num_states), 0xFF);
    std::vector<int> queue;
    queue.reserve(static_cast<size_t>(num_states));

    table[0] = 0;
    queue.push_back(0);

    size_t head = 0;
    while (head < queue.size()) {
        int state = queue[head++];
        uint8_t next_dist = static_cast<uint8_t>(table[state] + 1);
        for (int m = 0; m < num_moves; ++m) {
            int next_state = step_fn(state, m);
            if (table[next_state] == 0xFF) {
                table[next_state] = next_dist;
                queue.push_back(next_state);
            }
        }
    }
}

} // namespace

KociembaSolver::KociembaSolver() {
    auto t0 = std::chrono::steady_clock::now();
    init_move_tables();
    init_pruning_tables();
    auto t1 = std::chrono::steady_clock::now();
    init_time_ms_ = std::chrono::duration<double, std::milli>(t1 - t0).count();
}

void KociembaSolver::init_move_tables() {
    const auto& moves = CubieCube::move_cubes();

    twist_move_.resize(static_cast<size_t>(N_TWIST) * NUM_MOVES);
    for (int t = 0; t < N_TWIST; ++t) {
        CubieCube c;
        c.set_twist(t);
        for (int m = 0; m < NUM_MOVES; ++m) {
            CubieCube next = c.multiply(moves[m]);
            twist_move_[t * NUM_MOVES + m] = static_cast<uint16_t>(next.get_twist());
        }
    }

    flip_move_.resize(static_cast<size_t>(N_FLIP) * NUM_MOVES);
    for (int f = 0; f < N_FLIP; ++f) {
        CubieCube c;
        c.set_flip(f);
        for (int m = 0; m < NUM_MOVES; ++m) {
            CubieCube next = c.multiply(moves[m]);
            flip_move_[f * NUM_MOVES + m] = static_cast<uint16_t>(next.get_flip());
        }
    }

    udslice_move_.resize(static_cast<size_t>(N_UDSLICE) * NUM_MOVES);
    for (int s = 0; s < N_UDSLICE; ++s) {
        CubieCube c;
        c.set_udslice(s);
        for (int m = 0; m < NUM_MOVES; ++m) {
            CubieCube next = c.multiply(moves[m]);
            udslice_move_[s * NUM_MOVES + m] = static_cast<uint16_t>(next.get_udslice());
        }
    }

    cp_move_.resize(static_cast<size_t>(N_CP) * 10);
    for (int cp = 0; cp < N_CP; ++cp) {
        CubieCube c;
        c.set_cp_coord(cp);
        for (int k = 0; k < 10; ++k) {
            CubieCube next = c.multiply(moves[PHASE2_MOVES[k]]);
            cp_move_[cp * 10 + k] = static_cast<uint16_t>(next.get_cp_coord());
        }
    }

    ep8_move_.resize(static_cast<size_t>(N_EP8) * 10);
    for (int ep8 = 0; ep8 < N_EP8; ++ep8) {
        CubieCube c;
        c.set_ep8_coord(ep8);
        for (int k = 0; k < 10; ++k) {
            CubieCube next = c.multiply(moves[PHASE2_MOVES[k]]);
            ep8_move_[ep8 * 10 + k] = static_cast<uint16_t>(next.get_ep8_coord());
        }
    }

    slice_perm_move_.resize(static_cast<size_t>(N_SLICE_PERM) * 10);
    for (int sp = 0; sp < N_SLICE_PERM; ++sp) {
        CubieCube c;
        c.set_slice_perm_coord(sp);
        for (int k = 0; k < 10; ++k) {
            CubieCube next = c.multiply(moves[PHASE2_MOVES[k]]);
            slice_perm_move_[sp * 10 + k] = static_cast<uint8_t>(next.get_slice_perm_coord());
        }
    }
}

void KociembaSolver::init_pruning_tables() {
    build_bfs_pruning(
        N_TWIST * N_UDSLICE,
        NUM_MOVES,
        prune_twist_slice_,
        [this](int state, int m) {
            int t = state / N_UDSLICE;
            int s = state % N_UDSLICE;
            int nt = twist_move_[t * NUM_MOVES + m];
            int ns = udslice_move_[s * NUM_MOVES + m];
            return nt * N_UDSLICE + ns;
        }
    );

    build_bfs_pruning(
        N_FLIP * N_UDSLICE,
        NUM_MOVES,
        prune_flip_slice_,
        [this](int state, int m) {
            int f = state / N_UDSLICE;
            int s = state % N_UDSLICE;
            int nf = flip_move_[f * NUM_MOVES + m];
            int ns = udslice_move_[s * NUM_MOVES + m];
            return nf * N_UDSLICE + ns;
        }
    );

    build_bfs_pruning(
        N_CP * N_SLICE_PERM,
        10,
        prune_cp_slice_,
        [this](int state, int k) {
            int cp = state / N_SLICE_PERM;
            int sp = state % N_SLICE_PERM;
            int ncp = cp_move_[cp * 10 + k];
            int nsp = slice_perm_move_[sp * 10 + k];
            return ncp * N_SLICE_PERM + nsp;
        }
    );

    build_bfs_pruning(
        N_EP8 * N_SLICE_PERM,
        10,
        prune_ep8_slice_,
        [this](int state, int k) {
            int ep8 = state / N_SLICE_PERM;
            int sp = state % N_SLICE_PERM;
            int nep8 = ep8_move_[ep8 * 10 + k];
            int nsp = slice_perm_move_[sp * 10 + k];
            return nep8 * N_SLICE_PERM + nsp;
        }
    );
}

bool KociembaSolver::is_phase2_move(int move_idx) {
    int axis = move_idx / 3;
    int power = move_idx % 3;
    return axis == FACE_U || axis == FACE_D || power == 1;
}

bool KociembaSolver::skip_axis(int axis, int last_axis) {
    if (last_axis < 0) return false;
    if (axis == last_axis) return true;
    // Canonical order for commuting opposite faces: U before D, R before L, F before B
    if (last_axis >= 3 && axis == last_axis - 3) return true;
    return false;
}

SolveResult KociembaSolver::solve_facelets(const std::string& facelets, int target_length, double max_extra_ms) const {
    CubieCube cube;
    std::string error;
    if (!CubieCube::from_facelets(facelets, cube, error)) {
        SolveResult res;
        res.ok = false;
        res.error = error;
        return res;
    }
    return solve(cube, target_length, max_extra_ms);
}

SolveResult KociembaSolver::solve(const CubieCube& cube, int target_length, double max_extra_ms) const {
    using Clock = std::chrono::steady_clock;
    auto t_start = Clock::now();
    Clock::time_point t_first_found;

    bool found = false;
    int best_len = 31;
    int best_p1 = 0;
    int best_p2 = 0;
    std::vector<int> best_moves;

    std::array<int, 16> p1_moves{};
    std::array<int, 24> p2_moves{};

    int current_max_d1 = 0;
    auto time_exceeded = [&]() -> bool {
        if (!found) return false;
        if (best_len <= 1) return true;
        if (best_len <= target_length && current_max_d1 >= 4) return true;
        double extra = std::chrono::duration<double, std::milli>(Clock::now() - t_first_found).count();
        return extra >= max_extra_ms;
    };

    auto search_phase2 = [&](auto& self, int cp, int ep8, int sp, int depth2, int max_d2, int last_axis) -> bool {
        int h2 = std::max(
            prune_cp_slice_[cp * N_SLICE_PERM + sp],
            prune_ep8_slice_[ep8 * N_SLICE_PERM + sp]
        );
        if (depth2 + h2 > max_d2) return false;
        if (depth2 == max_d2) {
            return cp == 0 && ep8 == 0 && sp == 0;
        }
        for (int k = 0; k < 10; ++k) {
            int m = PHASE2_MOVES[k];
            int axis = m / 3;
            if (skip_axis(axis, last_axis)) continue;
            p2_moves[depth2] = m;
            int ncp = cp_move_[cp * 10 + k];
            int nep8 = ep8_move_[ep8 * 10 + k];
            int nsp = slice_perm_move_[sp * 10 + k];
            if (self(self, ncp, nep8, nsp, depth2 + 1, max_d2, axis)) {
                return true;
            }
        }
        return false;
    };

    auto search_phase1 = [&](auto& self, int twist, int flip, int udslice, int depth1, int max_d1, int last_axis) -> void {
        if (time_exceeded()) return;

        int h1 = std::max(
            prune_twist_slice_[twist * N_UDSLICE + udslice],
            prune_flip_slice_[flip * N_UDSLICE + udslice]
        );
        if (depth1 + h1 > max_d1) return;

        if (depth1 == max_d1) {
            CubieCube c1 = cube;
            for (int i = 0; i < depth1; ++i) {
                c1.apply_move(p1_moves[i]);
            }
            int cp = c1.get_cp_coord();
            int ep8 = c1.get_ep8_coord();
            int sp = c1.get_slice_perm_coord();

            int h2 = std::max(
                prune_cp_slice_[cp * N_SLICE_PERM + sp],
                prune_ep8_slice_[ep8 * N_SLICE_PERM + sp]
            );
            int max_d2_limit = std::min(18, best_len - 1 - depth1);
            for (int max_d2 = h2; max_d2 <= max_d2_limit; ++max_d2) {
                if (search_phase2(search_phase2, cp, ep8, sp, 0, max_d2, last_axis)) {
                    if (!found) {
                        t_first_found = Clock::now();
                    }
                    found = true;
                    best_p1 = depth1;
                    best_p2 = max_d2;
                    best_len = depth1 + max_d2;
                    best_moves.clear();
                    best_moves.reserve(best_len);
                    for (int i = 0; i < depth1; ++i) best_moves.push_back(p1_moves[i]);
                    for (int i = 0; i < max_d2; ++i) best_moves.push_back(p2_moves[i]);
                    break;
                }
            }
            return;
        }

        for (int m = 0; m < NUM_MOVES; ++m) {
            int axis = m / 3;
            if (skip_axis(axis, last_axis)) continue;
            if (h1 == 0 && is_phase2_move(m)) continue;

            p1_moves[depth1] = m;
            int nt = twist_move_[twist * NUM_MOVES + m];
            int nf = flip_move_[flip * NUM_MOVES + m];
            int ns = udslice_move_[udslice * NUM_MOVES + m];
            self(self, nt, nf, ns, depth1 + 1, max_d1, axis);
            if (time_exceeded()) return;
        }
    };

    int start_twist = cube.get_twist();
    int start_flip = cube.get_flip();
    int start_slice = cube.get_udslice();

    for (int max_d1 = 0; max_d1 <= 12; ++max_d1) {
        current_max_d1 = max_d1;
        if (found && max_d1 >= best_len) break;
        if (time_exceeded()) break;
        search_phase1(search_phase1, start_twist, start_flip, start_slice, 0, max_d1, -1);
    }

    auto t_end = Clock::now();

    SolveResult result;
    result.ok = found;
    result.solve_time_ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
    if (found) {
        result.moves = std::move(best_moves);
        result.notation = format_moves(result.moves);
        result.phase1_length = best_p1;
        result.phase2_length = best_p2;
    } else {
        result.error = "Solver failed to find a solution within depth limits.";
    }
    return result;
}

} // namespace rubik
