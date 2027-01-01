# =============================================================================
# Makefile - one command to configure AND build Haunt
# =============================================================================
#
# USAGE
#   make            configure with CMake and build
#   make test       build, then run the smoke test (small dataset)
#   make clean      delete the build directory
#   make help       show this list
#
# The finished program is  build/bin/haunt  (haunt.exe on Windows).
#
# PORTABILITY
# This file is deliberately free of Unix-only tools. Every action is a CMake
# or CTest command, so it works with GNU make on Linux, macOS and Windows
# (MinGW's `mingw32-make`, MSYS2, Git Bash, WSL), whatever the shell is.
# Quotes and redirection characters are avoided in `echo` lines because
# Windows cmd.exe would print or interpret them.
#
# No GNU make? Use the equivalent single command, which needs only CMake:
#   cmake -P build.cmake
#
# This Makefile is only a thin wrapper around CMake. The real build
# description lives in CMakeLists.txt.
#
# Variables you can override on the command line, for example:
#   make BUILD_TYPE=Debug
#   make JOBS=4
#   make BUILD_DIR=out
# =============================================================================

# ---- Settings (override on the command line) ---------------------------------

# Directory where CMake puts all generated files (out-of-source build).
BUILD_DIR  ?= build

# Release = optimised build (fast data generation). Use Debug for debugging.
BUILD_TYPE ?= Release

# Number of parallel compile jobs. Empty means "let CMake decide".
JOBS       ?=

# The CMake and CTest executables (override to use a specific install).
CMAKE      ?= cmake
CTEST      ?= ctest

# ---- Targets -----------------------------------------------------------------

# "Phony" targets are commands, not files. Declaring them stops make from
# getting confused if a file with the same name ever exists.
.PHONY: all configure build test clean help

# The first target is the default one: plain `make` runs `all`, which performs
# BOTH steps (`build` depends on `configure`, so configure always runs first,
# even with parallel make).
all: build

# Step 1: configure. `-S .` is the source folder, `-B` the build folder.
# CMake reads CMakeLists.txt and generates the real build files there.
# -DCMAKE_BUILD_TYPE is used by single-config generators (Makefiles, Ninja);
# multi-config generators (Visual Studio, Xcode) ignore it and use --config
# in the build step instead.
configure:
	@echo [haunt] Configuring: $(BUILD_TYPE) in $(BUILD_DIR)
	$(CMAKE) -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)

# Step 2: build (compile datagen.cpp). Re-running is cheap: CMake only recompiles
# what changed.
build: configure
	@echo [haunt] Building
	$(CMAKE) --build $(BUILD_DIR) --config $(BUILD_TYPE) --parallel $(JOBS)
	@echo [haunt] Done. Program: $(BUILD_DIR)/bin/haunt

# Run the smoke test defined in CMakeLists.txt (tests/smoke.cmake).
# `cmake -E chdir` changes folder in a portable way (no `cd` needed).
test: all
	$(CMAKE) -E chdir $(BUILD_DIR) $(CTEST) -C $(BUILD_TYPE) --output-on-failure

# Remove everything that `make` created. `cmake -E rm -rf` works everywhere
# and does not complain if the folder does not exist.
clean:
	$(CMAKE) -E rm -rf $(BUILD_DIR)

# Print a concise, beginner-friendly usage summary.
help:
	@echo Haunt-trainer commands:
	@echo   make             Build Haunt in build/bin/
	@echo   make test        Build Haunt and run the smoke test
	@echo   make clean       Remove the build directory
	@echo   make help        Show this help
	@echo
	@echo Options:
	@echo   BUILD_TYPE=Debug or Release   Select the build type, default Release
	@echo   BUILD_DIR=folder              Use a different build directory, default build
	@echo   JOBS=n                        Set the number of parallel build jobs
	@echo
	@echo Examples:
	@echo   make BUILD_TYPE=Debug
	@echo   make BUILD_DIR=out JOBS=4
	@echo
	@echo Without GNU make, use: cmake -P build.cmake
