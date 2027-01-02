# =============================================================================
# Makefile - one command to configure AND build Haunt
# =============================================================================
#
# USAGE
#   make            configure with CMake and build
#   make generate   build Haunt and generate the training and test datasets
#   make train      train an Equinox model from the generated datasets
#   make pipeline   generate both datasets, then train the Equinox model
#   make smoke      build, then run the smoke test (small dataset)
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
#   make TRAINGEN_CONFIG=samples/my-train.json
#   make TESTGEN_CONFIG=samples/my-test.json
#   make EQUINOX_LEARNER=/path/to/equinox-learner
#   make EQUINOX_CONFIG=samples/my-equinox.json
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

# Programs and configuration files used by the data-generation/training flow.
# All paths are relative to the project root unless an absolute path is given.
DATAGEN         ?= $(BUILD_DIR)/bin/haunt
TRAINGEN_CONFIG ?= samples/traingen.json
TESTGEN_CONFIG  ?= samples/testgen.json
EQUINOX_LEARNER ?= equinox-learner
EQUINOX_CONFIG  ?= samples/equinox.json

# ---- Targets -----------------------------------------------------------------

# "Phony" targets are commands, not files. Declaring them stops make from
# getting confused if a file with the same name ever exists.
.PHONY: all configure build generate train pipeline smoke clean help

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

# Generate both datasets used by the learner. The two configuration files are
# separate so the training and test sets can use different sample counts or
# generation parameters. Override TRAINGEN_CONFIG and TESTGEN_CONFIG when
# using custom configurations.
generate: build
	@echo [haunt] Generating training dataset with $(TRAINGEN_CONFIG)
	$(DATAGEN) $(TRAINGEN_CONFIG)
	@echo [haunt] Generating test dataset with $(TESTGEN_CONFIG)
	$(DATAGEN) $(TESTGEN_CONFIG)
	@echo [haunt] Datasets generated

# Train the Equinox model. EQUINOX_LEARNER may be a command on PATH or a full
# path to the executable. Run make generate first unless the configured
# trainset and testset already exist.
train:
	@echo [haunt] Training with $(EQUINOX_CONFIG)
	$(EQUINOX_LEARNER) -c $(EQUINOX_CONFIG)
	@echo [haunt] Training complete

# Run the complete data-generation and training workflow in the required order.
# A recursive make is used so train starts only after generate has succeeded,
# while still preserving any variable overrides supplied by the user.
pipeline: generate
	$(MAKE) train

# Run the smoke test defined in CMakeLists.txt (tests/smoke.cmake).
# `cmake -E chdir` changes folder in a portable way (no `cd` needed).
smoke: all
	$(CMAKE) -E chdir $(BUILD_DIR) $(CTEST) -C $(BUILD_TYPE) --output-on-failure

# Remove everything that `make` created. `cmake -E rm -rf` works everywhere
# and does not complain if the folder does not exist.
clean:
	$(CMAKE) -E rm -rf $(BUILD_DIR)

# Print a concise, beginner-friendly usage summary.
help:
	@echo Haunt-trainer commands:
	@echo   make             Build Haunt in build/bin/
	@echo   make generate    Generate trainset.json and testset.json
	@echo   make train       Train the Equinox model
	@echo   make pipeline    Generate datasets and train the model
	@echo   make smoke       Build Haunt and run the smoke test
	@echo   make clean       Remove the build directory
	@echo   make help        Show this help
	@echo
	@echo Options:
	@echo   BUILD_TYPE=Debug or Release   Select the build type, default Release
	@echo   BUILD_DIR=folder              Use a different build directory, default build
	@echo   JOBS=n                        Set the number of parallel build jobs
	@echo   TRAINGEN_CONFIG=file          Training config, default samples/traingen.json
	@echo   TESTGEN_CONFIG=file           Test config, default samples/testgen.json
	@echo   DATAGEN=program               Haunt executable, default build/bin/haunt
	@echo   EQUINOX_LEARNER=program       Learner executable, default equinox-learner
	@echo   EQUINOX_CONFIG=file           Learner config, default samples/equinox.json
	@echo
	@echo Examples:
	@echo   make generate
	@echo   make train
	@echo   make generate TRAINGEN_CONFIG=samples/custom-train.json
	@echo   make train EQUINOX_LEARNER=C:/tools/equinox-learner.exe
	@echo
	@echo Without GNU make, use: cmake -P build.cmake
