#!/usr/bin/env sh
set -eu

mkdir -p bin

CXX_BIN="${CXX:-}"
if [ -z "$CXX_BIN" ]; then
  if command -v g++ >/dev/null 2>&1; then
    CXX_BIN="g++"
  elif command -v clang++ >/dev/null 2>&1; then
    CXX_BIN="clang++"
  else
    echo "Error: no C++ compiler (g++ or clang++) found." >&2
    exit 1
  fi
fi

EXTRA_FLAGS=""
if [ "$(uname -s)" = "Linux" ] && [ "$CXX_BIN" = "g++" ]; then
  EXTRA_FLAGS="-static-libstdc++ -static-libgcc"
fi

echo "Building bin/rubik_worker with $CXX_BIN..."
# Try static libstdc++/libgcc on Linux first, fall back to dynamic if static libs are absent
if ! $CXX_BIN -std=c++17 -O2 $EXTRA_FLAGS backend/worker.cpp backend/cube.cpp backend/solver.cpp -o bin/rubik_worker 2>/dev/null; then
  $CXX_BIN -std=c++17 -O2 backend/worker.cpp backend/cube.cpp backend/solver.cpp -o bin/rubik_worker
fi

chmod +x bin/rubik_worker
echo "Built bin/rubik_worker successfully."
