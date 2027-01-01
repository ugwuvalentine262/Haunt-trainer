# Haunt-trainer

Haunt-trainer generates tic-tac-toe training data for an Equinox decision-tree
model. The main program is Haunt, the dataset generator. Equinox is used from
the command line afterward to train and evaluate the model.

## Workflow

```text
Haunt dataset generator  ->  dataset.json  ->  equinox-learner  ->  model.bin
```

The repository contains two example configuration files:

- `samples/datagen.json` configures Haunt.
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

## 2. Generate the dataset

Run Haunt with the example configuration:

```sh
build/bin/haunt samples/datagen.json
```

On Windows Command Prompt, use:

```bat
build\bin\haunt.exe samples\datagen.json
```

This reads [samples/datagen.json](samples/datagen.json) and writes the dataset
to `dataset.json` in the project root.

Haunt plays random self-play games. Draws are discarded, and the winning
player's moves become labelled samples. Certainty decays for earlier winning
moves.

## 3. Train the Equinox model

After the dataset has been generated, run:

```sh
equinox-learner -c samples/equinox.json
```

The learner reads `dataset.json`, trains an ensemble of decision trees,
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

## Configuration files

Use `samples/datagen.json` only with Haunt:

```sh
build/bin/haunt samples/datagen.json
```

Use `samples/equinox.json` only with Equinox's learner:

```sh
equinox-learner -c samples/equinox.json
```

The paths in both files are relative to the project root, so run these commands
from the root of Haunt-trainer. Do not create generated files inside `samples/`.

## Tests

Build and run Haunt's smoke test with:

```sh
make test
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
make test   Build Haunt and run the smoke test
make clean  Remove the build directory
```

Useful options include `BUILD_TYPE=Debug`, `BUILD_DIR=out`, and `JOBS=4`.
