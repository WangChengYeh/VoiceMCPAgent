CXX ?= c++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -O2
.PHONY: test clean
test:
	mkdir -p build
	$(CXX) $(CXXFLAGS) -pthread -Iinclude src/*.cpp tests/core.cpp -o build/core_tests
	./build/core_tests
clean:
	rm -rf build
