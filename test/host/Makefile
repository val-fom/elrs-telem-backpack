# Tests that run on your computer (the "host"), not on the ESP32 (the "target").
# They only use lib/elrs_telem, which has no Arduino dependencies.
#
#   make -C test/host         build and run every test_*.cpp
#   make -C test/host clean
#
# -Werror: any warning fails the build.
# -fsanitize=address,undefined: crash loudly on out-of-bounds reads and
# undefined behaviour instead of silently giving wrong numbers.

LIB      := ../../lib/elrs_telem
BUILD    := build
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I$(LIB)

LIB_SRCS := $(wildcard $(LIB)/*.cpp)
LIB_HDRS := $(wildcard $(LIB)/*.h)
TESTS    := $(patsubst %.cpp,$(BUILD)/%,$(wildcard test_*.cpp))

test: compile_flags.txt $(TESTS)
	@for t in $(TESTS); do echo "== $$t"; ./$$t || exit 1; done

$(BUILD)/%: %.cpp check.h $(LIB_SRCS) $(LIB_HDRS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ $< $(LIB_SRCS)

# Flags for clangd (editor), generated from CXXFLAGS so they live in one place.
# Codegen-only flags (-O, -g, -fsanitize) don't matter for the editor.
compile_flags.txt: Makefile
	@printf '%s\n' -xc++ $(filter-out -O% -g -fsanitize=%,$(CXXFLAGS)) > $@

clean:
	rm -rf $(BUILD)

.PHONY: test clean
