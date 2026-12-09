# Rubik's Cube Solver

A fast 3×3×3 Rubik's Cube solver built with an interactive **HTML / CSS / JavaScript** frontend and a **C++17** backend implementing **Kociemba's Two-Phase IDA\* Algorithm** with move tables and BFS-computed pruning tables.

## Project Structure

- `backend/`
  - `cube.hpp`, `cube.cpp` — Cubie-level cube model, 54-char `URFDLB` facelet mapping, state validation (color counts, corner twist, edge flip, permutation parity), and Kociemba coordinates.
  - `solver.hpp`, `solver.cpp` — Kociemba Two-Phase IDA\* solver with precomputed move tables (`twist`, `flip`, `udslice`, `cp`, `ep8`, `slice_perm`) and BFS pruning tables.
  - `server.hpp`, `server.cpp` — Zero-dependency POSIX socket HTTP server serving the frontend and JSON API endpoints (`/api/health`, `/api/solve`, `/api/scramble`, `/api/apply`, `/api/validate`).
  - `main.cpp` — CLI and HTTP server entrypoint.
  - `worker.cpp` — Persistent stdin/stdout JSON C++ worker used by the Vercel serverless API.
  - `tests.cpp` — Unit tests for visual move accuracy, coordinate round-trips, validation errors, superflip, and 50 random scrambles.
- `api/index.js` — Vercel Node.js serverless API wrapper invoking the compiled C++ `bin/rubik_worker`.
- `frontend/`
  - `index.html`, `styles.css`, `app.js` — Interactive 3D cube preview, synchronized 2D net, manual move pad, and step-by-step solution playback.
- `vercel.json`, `package.json`, `scripts/build-vercel.sh` — Vercel build & deployment configuration.
- `Makefile` — Local build, test, and run targets.

## Run Locally

```sh
make run
```

Then open [http://127.0.0.1:8080](http://127.0.0.1:8080) in your browser.

### Run C++ Unit Tests

```sh
make test
```

### Solve via CLI

```sh
./build/rubik_solver --moves "R U R' U' F2 L' D2"
```

## Deploy to Vercel

1. **Via Vercel CLI**:
   ```sh
   npx vercel
   npx vercel --prod
   ```
2. **Via GitHub + Vercel Dashboard**:
   Push this repository to GitHub and import it in Vercel. `vercel.json` automatically compiles `bin/rubik_worker` with `g++` during `npm run build`, serves `frontend/` statically, and routes `/api/*` to `api/index.js`.
