# Haunt-trainer

Haunt-trainer generates tic-tac-toe training data for an Equinox decision-tree
model. The main program is Haunt, the dataset generator. Equinox is used from
the command line afterward to train and evaluate the model.

## Workflow

```text
make generate  ->  trainset.json and testset.json  ->  make train  ->  model.bin
```

The complete workflow can also be run with one command:

```sh
make pipeline
```

The repository contains two example configuration files:

- `samples/traingen.json` configures Haunt for training data.
- `samples/testgen.json` configures Haunt for test data.
- `samples/equinox.json` configures Equinox's offline learner.

The `samples/` folder contains tracked configuration files only. Generated
outputs are always written to the project root.

## Requirements

- A C++17 compiler
- CMake 3.17 or newer
- Equinox built and its `equinox-learner` executable available on `PATH`

Add the directory containing `equinox-learner` (or `equinox-learner.exe`) to
`PATH`. This lets you run the learner from the Haunt-trainer root without
specifying its full path.

## 1. Build Haunt

From this project's root:

```sh
cmake -P build.cmake
```

The executable is created at:

```text
Windows:     build/bin/haunt.exe
macOS/Linux: build/bin/haunt
```

## 2. Generate the training and test datasets

Generate both datasets with one command:

```sh
make generate
```

This builds Haunt if necessary, then runs it twice:

- `samples/traingen.json` creates `trainset.json`.
- `samples/testgen.json` creates `testset.json`.

Both output files are written to the project root. The `samples/` folder is not
modified.

Haunt plays random self-play games. Draws are discarded, and the winning
player's moves become labelled samples. Certainty decays for earlier winning
moves.

## 3. Train the Equinox model

After generating the datasets, run:

```sh
make train
```

To generate the datasets and train the model in one step, use `make pipeline`.

This runs `equinox-learner` with [samples/equinox.json](samples/equinox.json).
The learner reads `trainset.json` and `testset.json`, trains an ensemble of decision trees,
tests the model, and writes:

- `model.bin` - the trained Equinox model
- `report.json` - training and testing results

Haunt's goal is one square, so the goal has arity `1`. Predicate `8` means
"empty square" in Haunt's state encoding, which identifies the legal move the
model should predict.

The complete learner configuration is in
[samples/equinox.json](samples/equinox.json). Equinox requires all learner
hyperparameter fields, but fields set to `"default"` use Equinox's built-in
defaults.

If `equinox-learner` is not on `PATH`, provide its path as a Make variable:

```sh
make train EQUINOX_LEARNER=/path/to/equinox-learner
```

## Configuration files

The default Make variables are:

```text
DATAGEN=build/bin/haunt
TRAINGEN_CONFIG=samples/traingen.json
TESTGEN_CONFIG=samples/testgen.json
EQUINOX_LEARNER=equinox-learner
EQUINOX_CONFIG=samples/equinox.json
```

Override the dataset-generation configurations when needed:

```sh
make generate TRAINGEN_CONFIG=samples/custom-train.json TESTGEN_CONFIG=samples/custom-test.json
```

Override the learner executable or its configuration in the same way:

```sh
make train EQUINOX_LEARNER=C:/tools/equinox-learner.exe EQUINOX_CONFIG=samples/custom-equinox.json
```

Run all commands from the root of Haunt-trainer. Do not create generated files
inside `samples/`.

## Tests

Build and run Haunt's smoke test with:

```sh
make smoke
```

If GNU make is unavailable, use CMake directly:

```sh
cmake -P build.cmake
cd build
ctest -C Release --output-on-failure
```

The smoke test checks dataset size, goal metadata, board facts, certainty
filtering, the game limit, and invalid input handling.

## Make commands

Run `make help` for a quick command reference. The main commands are:

```text
make        Build Haunt
make generate  Generate trainset.json and testset.json
make train   Train the Equinox model
make pipeline  Generate datasets and train the model
make smoke  Build Haunt and run the smoke test
make clean  Remove the build directory
```

Useful options include `BUILD_TYPE=Debug`, `BUILD_DIR=out`, and `JOBS=4`.
