CXX ?= clang++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic

BIN_DIR = build
SERVER_BIN = $(BIN_DIR)/rubik_solver
TEST_BIN = $(BIN_DIR)/rubik_tests

.PHONY: all test run clean

all: $(SERVER_BIN)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(SERVER_BIN): backend/main.cpp backend/cube.cpp backend/solver.cpp backend/server.cpp backend/cube.hpp backend/solver.hpp backend/server.hpp | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) backend/main.cpp backend/cube.cpp backend/solver.cpp backend/server.cpp -o $(SERVER_BIN)

$(TEST_BIN): backend/tests.cpp backend/cube.cpp backend/solver.cpp backend/cube.hpp backend/solver.hpp | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) backend/tests.cpp backend/cube.cpp backend/solver.cpp -o $(TEST_BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

run: $(SERVER_BIN)
	./$(SERVER_BIN) --port 8080 --web frontend

clean:
	rm -rf $(BIN_DIR)
