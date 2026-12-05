LIB := ../../lib/elrs_telem
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I$(LIB)

test: test_parsers
	./test_parsers

test_parsers: test_parsers.cpp $(wildcard $(LIB)/*.cpp) $(wildcard $(LIB)/*.h)
	$(CXX) $(CXXFLAGS) -o $@ test_parsers.cpp $(wildcard $(LIB)/*.cpp)

clean:
	rm -f test_parsers

.PHONY: test clean
