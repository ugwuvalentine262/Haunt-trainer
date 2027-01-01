# Haunt

Haunt is a tic-tac-toe **self-play data generator** for
[Equinox](#relationship-to-equinox). Two agents play random games against
each other, and the moves of the **winning** agent are written to a dataset
file in the JSON format that `equinox::dataset` reads.

- Neither agent has a strategy: each picks an empty square uniformly at random.
- The agent that moves first is also chosen at random for every game.
- Drawn games are discarded; the loser's moves are never logged.
- Only the C++ standard library is used (no JSON library, no dependencies).

## Platforms

Haunt and its build files are cross-platform: **Windows** (MSVC or MinGW),
**macOS** and **Linux**. The program uses only the C++ standard library, and
the build never relies on Unix-only tools. Commands below work in Windows
PowerShell and Command Prompt as well as in macOS/Linux terminals unless
noted.

## Requirements

| Tool | Version | Notes |
|------|---------|-------|
| C++ compiler | C++17 capable (GCC 7+, Clang 5+, MSVC 2017+) | Visual Studio Build Tools on Windows, Xcode Command Line Tools on macOS, GCC or Clang on Linux |
| CMake | 3.17 or newer | Includes `ctest`. Windows: `winget install Kitware.CMake`. macOS: `brew install cmake`. Linux: `sudo apt install cmake` |
| GNU make | any | **Optional.** Only for the `make` shortcut |

## Build

There are two equivalent one-command builds. Each configures **and** builds.

**Any platform, CMake only (recommended on Windows):**

```sh
cmake -P build.cmake
```

**With GNU make (macOS, Linux, MSYS2, Git Bash, WSL, or `mingw32-make` on Windows):**

```sh
make
```

The finished program is placed in the same location on every platform:

| Platform | Program |
|----------|---------|
| Windows | `build\bin\haunt.exe` |
| macOS / Linux | `build/bin/haunt` |

`make` shortcuts:

| Command | What it does |
|---------|--------------|
| `make` | Configure with CMake and build |
| `make check` | Build, then run the smoke test (small datasets) |
| `make clean` | Delete the `build/` directory |
| `make help` | Show the list of commands |

Options (the same names work for both build commands):

```sh
make BUILD_TYPE=Debug              cmake -DBUILD_TYPE=Debug -P build.cmake
make BUILD_DIR=out                 cmake -DBUILD_DIR=out -P build.cmake
make JOBS=4                        (make only: parallel compile jobs)
                                   cmake -DGENERATOR=Ninja -P build.cmake
```

`BUILD_TYPE` defaults to `Release` (optimised, fast data generation) and
`BUILD_DIR` to `build`.

### By hand

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cd build && ctest -C Release           # optional smoke test (see Test below)
```

To install (`/usr/local` on macOS/Linux, `Program Files` on Windows; may need
administrator rights, or pass `--prefix <folder>`):

```sh
cmake --install build --config Release
```

### Without CMake

```sh
g++ -std=c++17 -O2 -Wall -Wextra -o haunt datagen.cpp     # GCC / MinGW
clang++ -std=c++17 -O2 -o haunt datagen.cpp               # Clang
cl /std:c++17 /O2 /EHsc datagen.cpp                       # MSVC (Developer prompt)
```

## Test

The smoke test checks that:

- a normal run writes exactly `num_samples` samples, with the goal id and
  arity;
- every sample has the fixed board facts, a consistent board, a goal on an
  empty square and a floating point certainty;
- `certainty_threshold` discards samples;
- reaching `max_games` gives exit code `2` and still writes the file;
- a missing or invalid field gives exit code `1`.

```sh
make check                                   # build, then run the test
```

Without `make` (build first with `cmake -P build.cmake`):

```sh
cd build
ctest -C Release --output-on-failure         # use -C Debug after a Debug build
```

You can also run the test script directly, from the project folder:

```sh
cmake -DHAUNT=build/bin/haunt -DWORKDIR=build/smoke -P tests/smoke.cmake
```

On Windows use `build/bin/haunt.exe` for `HAUNT`. On success it prints
`smoke test passed`; any failure stops with an error message.

## About the build scripts

| File | Purpose |
|------|---------|
| `CMakeLists.txt` | The real build description: compiler settings, where the program goes, the test, install rule |
| `build.cmake` | A CMake script that runs the two build steps (configure, then compile) in one command: `cmake -P build.cmake`. `-P` means "run this file as a script". Needs only CMake |
| `Makefile` | The same one-command build for people who prefer `make`. Just calls CMake |
| `tests/smoke.cmake` | The smoke test script, started by `ctest` / `make check` |

All of them are written with CMake commands only (no shell tools), which is
why they behave the same on Windows, macOS and Linux.

## Usage

```sh
build/bin/haunt input.json          # macOS / Linux
build\bin\haunt.exe input.json      # Windows
```

(Below, `haunt` stands for that path.) Haunt takes exactly one argument: the path of a JSON input file.

### Input file

A single flat JSON object:

```json
{
  "goal_id": 1,
  "decay_rate": 0.5,
  "certainty_threshold": 0.1,
  "num_samples": 10000,
  "max_games": 100000,
  "dataset_file": "dataset.json"
}
```

All six keys are **required**. Unknown keys are ignored with a warning.

| Key | Type / range | Meaning |
|-----|--------------|---------|
| `goal_id` | whole number, 0 to 4294967295 (2^32 - 1), plain digits only | Written to the dataset as `goal.id` |
| `decay_rate` | number in [0, 1] | How fast certainty fades into the past |
| `certainty_threshold` | number in [0, 1) | Samples with a certainty less than or equal to this are discarded |
| `num_samples` | whole number >= 1 | Number of samples to write |
| `max_games` | whole number >= 1 | Cap on games played, draws included |
| `dataset_file` | non-empty string | Where the dataset is written |

**Certainty.** The winner's last move has certainty `1`, the winner's previous
move `decay_rate`, the one before that `decay_rate^2`, and so on. The loser's
moves are skipped. With `decay_rate` 0.5, a threshold of `0.25` keeps 1 and
0.5 and discards everything else.

Relative paths are relative to the folder you run the program from. Use
forward slashes (`/`) in paths inside JSON; they work on Windows too.

## Output

One **dataset file**, different on every run:

```
{
  "goal": {"id": <goal_id>, "arity": 1},
  "samples": [
    {"state": {"concepts": [...], "roles": [...]}, "goal": [<square>], "certainty": <number>},
    ...
  ]
}
```

- `state`: the board **before** the winner's move, seen from the winner's side.
- `goal`: the square the winner then played (0 to 8).
- `certainty`: a number in (0, 1], always written as floating point (`1.0`,
  never `1`).

### State encoding

Every object is a numbered constant:

| Constants | Object |
|-----------|--------|
| 0-8 | squares, row by row from the top left |
| 9-11 | rows, top to bottom |
| 12-14 | columns, left to right |
| 15-19 | diagonals (`\` direction), short ones included |
| 20-24 | anti-diagonals (`/` direction), short ones included |
| 25-28 | lines: of rows, columns, diagonals, anti-diagonals |
| 29 onwards | pieces on the board, in square order |

Concepts are written `[predicate, constant]`:

| Predicate | Meaning |
|-----------|---------|
| 0 | square |
| 1 | row |
| 2 | column |
| 3 | diagonal |
| 4 | anti-diagonal |
| 5 | line |
| 6 | friend piece |
| 7 | enemy piece |
| 8 | empty square |

Roles are written `[predicate, subject, object]`:

| Predicate | Meaning |
|-----------|---------|
| 9 | on: square on its row, column, diagonal and anti-diagonal |
| 10 | occupies: piece on a square |
| 11 | parent: line of each of its rows, columns, diagonals or anti-diagonals |
| 12 | perpendicular: rows and columns lines, diagonals and anti-diagonals lines (both ways) |

Facts about squares, rows, columns, diagonals and lines are the same in every
sample. Only empty squares and pieces change.

**Example.** Board before the winner's move (F = friend, E = enemy,
. = empty), and the winner plays square 8:

```
F E .
. F E
. . .
```

| Part | Facts that depend on this board |
|------|---------------------------------|
| concepts | `[8,2] [8,3] [8,6] [8,7] [8,8] [6,29] [7,30] [6,31] [7,32]` |
| roles | `[10,29,0] [10,30,1] [10,31,4] [10,32,5]` |
| goal | `[8]` |

## Console output and exit codes

| Stream | Content |
|--------|---------|
| `std::cerr` | errors and warnings that need attention |
| `std::clog` | information while running (settings, progress every 2 seconds) |
| `std::cout` | the final summary |

They can be redirected separately. For example `haunt input.json 2> log.txt`
saves only the messages of `cerr` and `clog` (works in cmd, PowerShell and
Unix shells).

| Code | Meaning |
|------|---------|
| `0` | Success |
| `1` | Error (bad command line, bad input file, files that cannot be written) |
| `2` | `max_games` was reached before `num_samples` samples were collected. Whatever was collected is still written; Equinox cannot load a file with no samples |

## Relationship to Equinox

The dataset file is in the format `equinox::dataset` reads. `goal_id` must fit
in 32 bits, certainty must be floating point, and the dataset needs at least
one sample.

## Project layout

```
.
├── CMakeLists.txt   CMake build description (the real build logic)
├── build.cmake      one-command build, CMake only: cmake -P build.cmake
├── Makefile         one-command build with GNU make: make
├── tests/
│   └── smoke.cmake  cross-platform smoke test run by ctest / make check
├── datagen.cpp      the whole program
└── README.md
```

Inside `datagen.cpp` the source is organised in six parts: helpers, input
parsing and validation (a small built-in JSON parser), random games, turning a
won game into samples, writing the output files, and statistics plus `main`.

## Troubleshooting

- **`cmake` is not recognised / not found**: install CMake (see Requirements)
  and open a new terminal so the PATH updates.
- **`make` is not recognised (Windows)**: use `cmake -P build.cmake` instead.
- **Compiler errors about C++17**: use a newer compiler. To pick one, set the
  `CXX` environment variable (for example `CXX=g++-11`) or pass a generator
  with `-DGENERATOR=...`. Delete the build folder after changing compilers.
- **Windows: no compiler found**: install Visual Studio Build Tools (the
  "Desktop development with C++" workload) or MinGW-w64, then use a fresh
  terminal.
- **`missing required field "..."`**: all six input keys are required.
- **`goal_id` rejected**: write plain digits, without quotes, a sign, a decimal
  point or an exponent, and no larger than 4294967295.
- **Exit code 2**: raise `max_games`, or lower `certainty_threshold`, so enough
  samples can be collected.
