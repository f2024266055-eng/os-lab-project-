# MemLab C++ core
#   make          build build/memlab
#   make test     unit tests (ASan+UBSan), CLI tests, independent cross-check
#   make demo     run every example in examples/
#   make clean

CXX     ?= g++
WARN    := -Wall -Wextra -Wpedantic -Werror
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++17 -D_POSIX_C_SOURCE=200809L $(WARN)
LDLIBS  := -lm

# Override MODULE_SRC when linking the real allocation or paging implementations.
MODULE_SRC ?= src/stubs.cpp
LIB_SRC := src/util.cpp src/json.cpp src/replace.cpp src/handler.cpp $(MODULE_SRC)
HDR     := src/memlab.h

all: build/memlab

build:
	mkdir -p build

build/memlab: $(LIB_SRC) src/main.cpp $(HDR) | build
	$(CXX) $(CXXFLAGS) -o $@ $(LIB_SRC) src/main.cpp $(LDLIBS)

# Tests are built with sanitizers so leaks and undefined behaviour fail them.
SAN := -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined -no-pie

build/test_core: $(LIB_SRC) tests/test_core.cpp $(HDR) | build
	$(CXX) -std=c++17 -D_POSIX_C_SOURCE=200809L $(WARN) $(SAN) -Isrc -o $@ $(LIB_SRC) tests/test_core.cpp $(LDLIBS)

build/memlab_asan: $(LIB_SRC) src/main.cpp $(HDR) | build
	$(CXX) -std=c++17 -D_POSIX_C_SOURCE=200809L $(WARN) $(SAN) -o $@ $(LIB_SRC) src/main.cpp $(LDLIBS)

build/test_core_plain: $(LIB_SRC) tests/test_core.cpp $(HDR) | build
	$(CXX) $(CXXFLAGS) -Isrc -o $@ $(LIB_SRC) tests/test_core.cpp $(LDLIBS)

test: build/memlab build/test_core build/memlab_asan
	./build/test_core
	MEMLAB_BIN=./build/memlab_asan sh tests/cli_tests.sh
	MEMLAB_BIN=./build/memlab python3 tests/crosscheck.py

valgrind: build/test_core_plain build/memlab
	valgrind --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all --error-exitcode=99 ./build/test_core_plain
	valgrind --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all --error-exitcode=99 ./build/memlab < examples/replace_clock.json > /dev/null

demo: build/memlab
	@for f in examples/*.json; do echo "== $$f"; ./build/memlab $$f | head -c 400; echo " ..."; done

clean:
	rm -rf build

.PHONY: all test valgrind demo clean
