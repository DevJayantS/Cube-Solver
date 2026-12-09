#include "cube.hpp"
#include "solver.hpp"

#include <cassert>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace rubik;

namespace {

// Independent visual 54-facelet rotation for verifying CubieCube moves.
void cycle4(std::string& s, int a, int b, int c, int d) {
    char tmp = s[d];
    s[d] = s[c];
    s[c] = s[b];
    s[b] = s[a];
    s[a] = tmp;
}

std::string rotate_facelet_visual(std::string s, int face) {
    int off = face * 9;
    // Rotate the 3x3 face itself clockwise
    cycle4(s, off + 0, off + 2, off + 8, off + 6);
    cycle4(s, off + 1, off + 5, off + 7, off + 3);

    switch (face) {
        case FACE_U:
            cycle4(s, 18, 36, 45, 9);
            cycle4(s, 19, 37, 46, 10);
            cycle4(s, 20, 38, 47, 11);
            break;
        case FACE_R:
            cycle4(s, 8, 45, 35, 26);
            cycle4(s, 5, 48, 32, 23);
            cycle4(s, 2, 51, 29, 20);
            break;
        case FACE_F:
            cycle4(s, 6, 9, 29, 44);
            cycle4(s, 7, 12, 28, 41);
            cycle4(s, 8, 15, 27, 38);
            break;
        case FACE_D:
            cycle4(s, 24, 15, 51, 42);
            cycle4(s, 25, 16, 52, 43);
            cycle4(s, 26, 17, 53, 44);
            break;
        case FACE_L:
            cycle4(s, 0, 18, 27, 53);
            cycle4(s, 3, 21, 30, 50);
            cycle4(s, 6, 24, 33, 47);
            break;
        case FACE_B:
            cycle4(s, 2, 36, 33, 17);
            cycle4(s, 1, 39, 34, 14);
            cycle4(s, 0, 42, 35, 11);
            break;
    }
    return s;
}

void test_visual_moves() {
    std::string solved = CubieCube::solved().to_facelets();
    assert(solved == "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB");

    for (int f = 0; f < 6; ++f) {
        CubieCube c = CubieCube::solved();
        c.apply_move(f * 3); // 90 deg clockwise
        std::string via_cubie = c.to_facelets();
        std::string via_visual = rotate_facelet_visual(solved, f);
        if (via_cubie != via_visual) {
            std::cerr << "Mismatch on face " << MOVE_NAMES[f * 3] << "\n"
                      << "  cubie : " << via_cubie << "\n"
                      << "  visual: " << via_visual << "\n";
            assert(false);
        }

        // Test order 4: 4 clockwise turns == solved
        CubieCube c4 = CubieCube::solved();
        for (int k = 0; k < 4; ++k) c4.apply_move(f * 3);
        assert(c4.is_solved());

        // Test X * X' == solved and X^2 == X2
        CubieCube c2 = CubieCube::solved();
        c2.apply_move(f * 3);
        c2.apply_move(f * 3);
        CubieCube c_sq = CubieCube::solved();
        c_sq.apply_move(f * 3 + 1);
        assert(c2.to_facelets() == c_sq.to_facelets());

        CubieCube c_inv = c;
        c_inv.apply_move(f * 3 + 2);
        assert(c_inv.is_solved());
    }

    // Also test non-commuting move sequence against visual simulation
    std::vector<int> seq = {0, 3, 6, 9, 12, 15, 2, 5, 8, 11, 14, 17};
    CubieCube cc = CubieCube::solved();
    std::string vis = solved;
    for (int m : seq) {
        cc.apply_move(m);
        int face = m / 3;
        int reps = (m % 3) + 1;
        for (int r = 0; r < reps; ++r) vis = rotate_facelet_visual(vis, face);
        assert(cc.to_facelets() == vis);
        CubieCube roundtrip;
        std::string err;
        bool ok = CubieCube::from_facelets(vis, roundtrip, err);
        assert(ok);
        assert(roundtrip.to_facelets() == vis);
    }
    std::cout << "[PASS] Visual facelet move verification\n";
}

void test_coordinates() {
    for (int t = 0; t < KociembaSolver::N_TWIST; ++t) {
        CubieCube c;
        c.set_twist(t);
        assert(c.get_twist() == t);
    }
    for (int f = 0; f < KociembaSolver::N_FLIP; ++f) {
        CubieCube c;
        c.set_flip(f);
        assert(c.get_flip() == f);
    }
    for (int s = 0; s < KociembaSolver::N_UDSLICE; ++s) {
        CubieCube c;
        c.set_udslice(s);
        assert(c.get_udslice() == s);
    }
    for (int sp = 0; sp < KociembaSolver::N_SLICE_PERM; ++sp) {
        CubieCube c;
        c.set_slice_perm_coord(sp);
        assert(c.get_slice_perm_coord() == sp);
    }
    for (int cp = 0; cp < KociembaSolver::N_CP; cp += 97) {
        CubieCube c;
        c.set_cp_coord(cp);
        assert(c.get_cp_coord() == cp);
    }
    for (int ep8 = 0; ep8 < KociembaSolver::N_EP8; ep8 += 97) {
        CubieCube c;
        c.set_ep8_coord(ep8);
        assert(c.get_ep8_coord() == ep8);
    }
    std::cout << "[PASS] Coordinate round-trip verification\n";
}

void test_validation() {
    CubieCube out;
    std::string err;
    assert(!CubieCube::from_facelets("UUUU", out, err));

    // Twisted corner
    std::string twisted = CubieCube::solved().to_facelets();
    std::swap(twisted[8], twisted[9]);
    assert(!CubieCube::from_facelets(twisted, out, err));

    // Flipped edge
    std::string flipped = CubieCube::solved().to_facelets();
    std::swap(flipped[7], flipped[19]);
    assert(!CubieCube::from_facelets(flipped, out, err));

    // Parity swap (swap two edges UF and UR)
    std::string parity = CubieCube::solved().to_facelets();
    std::swap(parity[7], parity[5]);
    std::swap(parity[19], parity[10]);
    assert(!CubieCube::from_facelets(parity, out, err));

    std::cout << "[PASS] Validation error checks\n";
}

void test_solver(const KociembaSolver& solver) {
    // Solved cube -> 0 moves
    {
        SolveResult r = solver.solve(CubieCube::solved());
        assert(r.ok && r.moves.empty());
    }

    // Single move
    {
        CubieCube c = CubieCube::solved();
        c.apply_move(parse_move("R"));
        SolveResult r = solver.solve(c);
        std::cout << "  Single move R: ok=" << r.ok << " len=" << r.moves.size()
                  << " notation='" << r.notation << "' err='" << r.error << "'\n";
        assert(r.ok && r.moves.size() == 1);
        for (int m : r.moves) c.apply_move(m);
        assert(c.is_solved());
    }

    // Superflip (known 20-move optimal position)
    // U R2 F B R B2 R U2 L B2 R U' D' R2 F R' L B2 U2 F2
    {
        std::vector<int> sf_moves;
        std::string err;
        assert(parse_moves("U R2 F B R B2 R U2 L B2 R U' D' R2 F R' L B2 U2 F2", sf_moves, err));
        CubieCube sf = CubieCube::solved();
        for (int m : sf_moves) sf.apply_move(m);
        SolveResult r = solver.solve(sf, 20, 200.0);
        assert(r.ok);
        CubieCube check = sf;
        for (int m : r.moves) check.apply_move(m);
        assert(check.is_solved());
        std::cout << "  Superflip solved in " << r.moves.size() << " moves ("
                  << r.solve_time_ms << " ms): " << r.notation << "\n";
    }

    // 50 random 25-move scrambles
    std::mt19937 rng(42);
    double total_ms = 0.0;
    size_t max_len = 0;
    size_t sum_len = 0;
    for (int trial = 0; trial < 50; ++trial) {
        CubieCube c = CubieCube::solved();
        int last_axis = -1;
        for (int step = 0; step < 25; ++step) {
            int m;
            do {
                m = static_cast<int>(rng() % NUM_MOVES);
            } while (m / 3 == last_axis);
            last_axis = m / 3;
            c.apply_move(m);
        }
        SolveResult r = solver.solve(c);
        assert(r.ok);
        CubieCube verify = c;
        for (int m : r.moves) verify.apply_move(m);
        assert(verify.is_solved());
        total_ms += r.solve_time_ms;
        max_len = std::max(max_len, r.moves.size());
        sum_len += r.moves.size();
    }
    std::cout << "[PASS] 50 random scrambles solved! Avg moves="
              << (static_cast<double>(sum_len) / 50.0)
              << ", Max moves=" << max_len
              << ", Avg time=" << (total_ms / 50.0) << " ms\n";
}

} // namespace

int main() {
    test_visual_moves();
    test_coordinates();
    test_validation();

    KociembaSolver solver;
    std::cout << "Solver initialized in " << solver.init_time_ms() << " ms\n";
    test_solver(solver);
    return 0;
}
