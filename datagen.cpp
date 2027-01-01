// =============================================================================
// Haunt - tic-tac-toe self-play data generator for Equinox
// =============================================================================
//
// WHAT THIS PROGRAM DOES
// ----------------------
// Two agents play tic-tac-toe against each other. Neither agent has a
// strategy: on every turn the agent to move picks one of the empty squares
// uniformly at random (every empty square is equally likely), and the agent
// that moves first is also chosen at random for every game.
//
// Games are played one after another until the dataset file holds the
// requested number of samples. Only the WINNING agent's moves are turned into
// samples:
//   * drawn games are thrown away (nobody won, so there is nothing to learn),
//   * the loser's moves are never logged. The loser only shows up as "enemy"
//     pieces on the board, from the winner's point of view.
//
// One file is written: the DATASET file.
//
// The dataset file is in the JSON format that equinox::dataset reads.
//
//
// HOW TO BUILD AND RUN
// --------------------
//   g++ -std=c++17 -O2 -Wall -Wextra -o haunt datagen.cpp
//   ./haunt input.json
//
// (-std=c++17 selects the C++17 language standard, -O2 turns on optimisation,
//  -Wall -Wextra turn on helpful compiler warnings.)
//
//
// THE INPUT FILE (one flat JSON object, strings and numbers only)
// ---------------------------------------------------------------
//   {
//     "goal_id":       1,                required, whole number in [0, 2^32 - 1]
//     "decay_rate":    0.5,              required, number in [0, 1]
//     "certainty_threshold": 0.1,        required, number in [0, 1)
//     "num_samples":   10000,            required, whole number >= 1
//     "max_games":     100000,           required, whole number >= 1
//     "dataset_file":  "dataset.json"    required, where the dataset is written
//   }
//
//   goal_id        MANDATORY. An unsigned 32-bit integer that names the goal
//                  this dataset is generated for. It is written to the
//                  dataset as "goal.id". The accepted range is 0 to
//                  4294967295 (2^32 - 1), written as a plain integer (no
//                  sign, decimal point, exponent or quotes).
//   decay_rate     How fast certainty fades into the past. The winner's last
//                  move has certainty 1. The winner's move before it has
//                  certainty decay_rate, the one before that decay_rate^2,
//                  and so on. (Only the winner's moves are counted, the
//                  loser's moves in between are skipped.)
//   certainty_threshold
//                  Samples whose certainty is LESS THAN OR EQUAL TO this value
//                  are discarded; only samples with a certainty strictly above
//                  it are kept. Because the threshold is never negative, a
//                  sample with a certainty of exactly 0 is ALWAYS discarded
//                  (0 is never above the threshold). Because the threshold is
//                  below 1, the winning move (certainty 1) is always kept.
//   num_samples    Exactly this many samples end up in the dataset file.
//   max_games      Safety cap on the total number of games played (draws
//                  count too). If it is reached before num_samples samples
//                  exist, whatever was collected is still written, an error
//                  is reported and the program exits with code 2.
//
// THE DATASET FILE
// ----------------
// One JSON object, one sample per move of a winning player:
//
//   {
//     "goal": {"id": <goal_id>, "arity": 1},
//     "samples": [
//       {"state": {"concepts": [...], "roles": [...]},
//        "goal": [<square>], "certainty": <number>},
//       ...
//     ]
//   }
//
//   state      the board as it was BEFORE the winner's move, seen from the
//              winner's side (see "STATE ENCODING").
//   goal       one constant: the square the winner then played.
//   certainty  number in (0, 1], always written as a floating point number
//              ("1.0", never "1") because Equinox rejects integers here.
//
// STATE ENCODING
// --------------
// Every object of the game is a CONSTANT (a number):
//
//     0 ..  8   squares, row by row from the top left
//     9 .. 11   rows, top to bottom
//    12 .. 14   columns, left to right
//    15 .. 19   diagonals ("\" direction), all five, short ones included
//    20 .. 24   anti-diagonals ("/" direction), all five
//    25 .. 28   lines: of rows, of columns, of diagonals, of anti-diagonals
//    29 ..      pieces on the board, numbered in square order
//
// Concepts, written [predicate, constant]:
//
//     0 square    1 row      2 column    3 diagonal    4 anti-diagonal
//     5 line      6 friend piece         7 enemy piece
//     8 empty square
//
// Roles, written [predicate, subject, object]:
//
//     9 on             square on its row, column, diagonal, anti-diagonal
//    10 occupies       piece occupies the square it is on
//    11 parent         line is the parent of each of its rows (or columns,
//                      diagonals, anti-diagonals)
//    12 perpendicular  rows line <-> columns line, and
//                      diagonals line <-> anti-diagonals line (both ways)
//
// Only pieces that are actually on the board exist as constants, so an empty
// board has no friend or enemy facts.
//
// A small example. Suppose the board before the winner's move looks like this
// (F = friend, E = enemy, . = empty) and the winner plays the bottom right
// square (square 8):
//
//         F E .          pieces are numbered in square order:
//         . F E              29 on square 0 (friend), 30 on square 1 (enemy),
//         . . .              31 on square 4 (friend), 32 on square 5 (enemy)
//
// The facts that change from board to board are then:
//
//     concepts  [8,2] [8,3] [8,6] [8,7] [8,8]     the empty squares
//               [6,29] [7,30] [6,31] [7,32]       friend and enemy pieces
//     roles     [10,29,0] [10,30,1] [10,31,4] [10,32,5]     occupies
//     goal      [8]
//
// All the other facts (squares, rows, columns, diagonals, lines and their
// relationships) are the same in every sample.
//
//
// EXIT CODES
// ----------
//   0  success
//   1  error (bad command line, bad input file, files that cannot be written)
//   2  max_games was reached before num_samples samples were collected
//
//
// WHERE THINGS GO
// ---------------
//   std::cerr  errors and warnings that need attention
//   std::clog  information while running (settings, progress)
//   std::cout  the final summary
//
// (All three print to the terminal. Keeping them apart lets you redirect them
//  separately, for example  ./haunt input.json 2> log.txt  saves only the
//  messages of cerr and clog to a file.)
//
//
// HOW THE SOURCE IS ORGANISED
// ---------------------------
//   Part 1  tiny helpers (constants and number formatting)
//   Part 2  reading and validating the input file (a small JSON parser)
//   Part 3  playing random games
//   Part 4  turning a won game into samples
//   Part 5  writing the dataset file
//   Part 6  statistics and the main program
// =============================================================================

// ---- Standard library headers ------------------------------------------------
// Each #include pulls in a piece of the C++ standard library. They are listed
// alphabetically, with a note on what this program needs from each one.
#include <algorithm>    // std::sort, std::unique, std::reverse, std::min
#include <array>        // std::array: a fixed-size array that knows its own size
#include <chrono>       // clocks and durations, used for progress reports and timing
#include <cmath>        // std::floor, std::isfinite, std::round
#include <cstdint>      // fixed-size integers such as std::uint8_t and std::uint64_t
#include <cstdio>       // std::snprintf: formatting numbers into text
#include <cstdlib>      // std::strtod: converting text into numbers
#include <fstream>      // std::ifstream / std::ofstream: reading and writing files
#include <iostream>     // std::cout, std::cerr, std::clog
#include <map>          // std::map: key -> value lookup table
#include <random>       // random number generation
#include <sstream>      // std::ostringstream: building text in memory
#include <stdexcept>    // std::runtime_error, std::logic_error
#include <string>       // std::string
#include <utility>      // std::pair
#include <vector>       // std::vector: a resizable array

// Everything below lives in an "anonymous namespace". That is the C++ way of
// saying "these names are private to this file". It prevents clashes if this
// code is ever combined with other code, and lets the compiler optimise
// better. Only main() (at the very bottom) is outside of it.
namespace {

// =============================================================================
// Part 1: tiny helpers
// =============================================================================

// The board is kSide x kSide. "constexpr" means the value is known while
// compiling, so it is a true constant.
constexpr int kSide = 3;
constexpr int kSquares = kSide * kSide;        // 9
constexpr int kDiagonals = 2 * kSide - 1;      // 5 in each direction

// The three possible states of a square, seen from the winner's side.
constexpr int kStateEmpty = 0;
constexpr int kStateEnemy = 1;
constexpr int kStateFriend = 2;

// ---- Constants of the logical state ------------------------------------------
// Each group of objects gets its own block of numbers. Every "first" value is
// built from the previous block, so the blocks can never overlap.
constexpr int kFirstSquare = 0;
constexpr int kFirstRow = kFirstSquare + kSquares;               // 9
constexpr int kFirstColumn = kFirstRow + kSide;                  // 12
constexpr int kFirstDiagonal = kFirstColumn + kSide;             // 15
constexpr int kFirstAntiDiagonal = kFirstDiagonal + kDiagonals;  // 20

// The four "line" constants, one per family of rows/columns/diagonals.
constexpr int kRowsLine = kFirstAntiDiagonal + kDiagonals;       // 25
constexpr int kColumnsLine = kRowsLine + 1;                      // 26
constexpr int kDiagonalsLine = kColumnsLine + 1;                 // 27
constexpr int kAntiDiagonalsLine = kDiagonalsLine + 1;           // 28

// Pieces come LAST because their number changes from sample to sample. This
// keeps every constant above the same in all samples.
constexpr int kFirstPiece = kAntiDiagonalsLine + 1;              // 29

// ---- Predicates --------------------------------------------------------------
// Concept predicates (one argument).
constexpr int kSquare = 0;          // is a square
constexpr int kRow = 1;             // is a row
constexpr int kColumn = 2;          // is a column
constexpr int kDiagonal = 3;        // is a diagonal
constexpr int kAntiDiagonal = 4;    // is an anti-diagonal
constexpr int kLine = 5;            // is one of the four lines
constexpr int kFriend = 6;          // is a piece of the winner
constexpr int kEnemy = 7;           // is a piece of the loser
constexpr int kEmpty = 8;           // is a square with no piece

// Role predicates (two arguments). Their numbers must differ from the concept
// numbers: Equinox does not allow one predicate to be both.
constexpr int kOn = 9;              // (square, row/column/diagonal/anti-diagonal)
constexpr int kOccupies = 10;       // (piece, square)
constexpr int kParent = 11;         // (line, member of its group)
constexpr int kPerpendicular = 12;  // (line, line)

// Converts a number to the shortest text that still reads back as exactly the
// same double (for example 0.1 stays "0.1" instead of becoming the longer
// 0.10000000000000001). The text is always a valid JSON number because this
// function is only called with finite values.
//
// How it works: a double needs at most 17 significant digits to be written
// down exactly, and most "nice" values need far fewer. So we try 15, then 16,
// then 17 digits and stop at the first one that converts back to the very
// same number.
std::string format_number(double value) {
    char buffer[64];  // plenty of room for any double written with 17 digits
    for (int precision = 15; precision <= 17; ++precision) {
        // snprintf writes the number into "buffer". "%.*g" means: "general
        // format, with the number of significant digits given by the next
        // argument". It writes things like 0.5, 0.125, 1 or 1e-05.
        std::snprintf(buffer, sizeof buffer, "%.*g", precision, value);

        // strtod converts the text back into a double. If we got the same
        // number back, this precision is enough.
        if (std::strtod(buffer, nullptr) == value) {
            break;
        }
    }
    return std::string(buffer);
}

// =============================================================================
// Part 2: reading the input file
// =============================================================================
//
// The input file is a flat JSON object that only contains strings and
// numbers, so a small hand-written parser is enough (no JSON library needed).
// It is strict: anything it does not understand is reported as an error with
// the line and column where the problem is.

// One value from the input file: a string, a number, or null.
struct JsonValue {
    bool is_null = false;    // true: the value is the JSON literal null
    bool is_string = false;  // true: the value is a string (when is_null is false)
    std::string text;        // the string itself (only used when is_string is true)
    double number = 0.0;     // the number itself (only used for numbers)

    // Exact integer reading of the number. A double has only 53 bits of
    // precision, so it cannot hold every uint64 (for example 2^64 - 1 would be
    // rounded). For this reason the parser ALSO keeps an exact copy of the
    // number whenever the number is written as a plain unsigned integer, i.e.
    // digits only: no minus sign, no fraction, no exponent ("7" qualifies,
    // while "-7", "7.0" and "7e0" do not). Fields that need an exact
    // integer (goal_id) read these members instead of "number".
    bool is_plain_uint = false;      // true: the token was digits only AND fits in a uint64
    std::uint64_t uint_value = 0;    // the exact value (only valid when is_plain_uint is true)
    bool is_uint_overflow = false;   // true: the token was digits only, but is larger than 2^64 - 1
};

// All fields of the input object: field name -> value.
// Example: the field  "num_samples": 10000  becomes the entry
//          fields["num_samples"] with number == 10000.
using Fields = std::map<std::string, JsonValue>;

// A parser reads text from left to right. "pos_" always points at the next
// character that has not been read yet.
class FlatJsonParser {
public:
    // The parser keeps a REFERENCE to the text (it does not copy it), so the
    // text must outlive the parser. That is the case in load_settings().
    explicit FlatJsonParser(const std::string& text) : text_(text) {}

    // Parses the whole text as one JSON object and returns its fields.
    // A valid object looks like:   { "key": value, "key": value, ... }
    Fields parse_object() {
        Fields fields;

        skip_whitespace();
        expect('{');
        skip_whitespace();

        if (!at_end() && text_[pos_] == '}') {
            ++pos_;  // an empty object "{}"
        } else {
            // Read "key": value pairs, separated by commas, until '}'.
            while (true) {
                skip_whitespace();
                const std::string key = parse_string();
                if (fields.count(key) != 0) {
                    fail("the key \"" + key + "\" appears more than once");
                }
                skip_whitespace();
                expect(':');
                skip_whitespace();
                fields[key] = parse_value();
                skip_whitespace();

                // After a value comes either ',' (another pair follows) or
                // '}' (the object is finished). Anything else is an error.
                if (at_end()) {
                    fail("the file ended before the closing '}'");
                }
                const char separator = text_[pos_++];
                if (separator == '}') {
                    break;
                }
                if (separator != ',') {
                    --pos_;  // step back so the error points at the bad character
                    fail("expected ',' or '}' after a value");
                }
            }
        }

        // Nothing but whitespace may follow the closing '}'.
        skip_whitespace();
        if (!at_end()) {
            fail("unexpected content after the closing '}'");
        }
        return fields;
    }

private:
    const std::string& text_;  // the text being parsed (not copied)
    std::size_t pos_ = 0;      // index of the next character to read

    // True when every character has been read.
    bool at_end() const { return pos_ >= text_.size(); }

    // Throws an error that tells the user where in the file the problem is.
    // "[[noreturn]]" tells the compiler that this function never returns
    // normally (it always throws), which silences some warnings.
    [[noreturn]] void fail(const std::string& message) const {
        // Work out the line and column of the current position by counting
        // the characters read so far.
        std::size_t line = 1;
        std::size_t column = 1;
        const std::size_t limit = std::min(pos_, text_.size());
        for (std::size_t i = 0; i < limit; ++i) {
            if (text_[i] == '\n') {
                ++line;
                column = 1;
            } else {
                ++column;
            }
        }
        throw std::runtime_error("line " + std::to_string(line) + ", column " +
                                 std::to_string(column) + ": " + message);
    }

    // Moves forward over spaces, tabs and line breaks, which JSON allows
    // between any two tokens.
    void skip_whitespace() {
        while (!at_end() && (text_[pos_] == ' ' || text_[pos_] == '\t' ||
                             text_[pos_] == '\n' || text_[pos_] == '\r')) {
            ++pos_;
        }
    }

    // Consumes the given character, or fails if something else is there.
    void expect(char wanted) {
        if (at_end() || text_[pos_] != wanted) {
            fail(std::string("expected '") + wanted + "'");
        }
        ++pos_;
    }

    // Parses a JSON string (the opening quote must be the next character).
    // Handles escape sequences such as \" and \n.
    std::string parse_string() {
        expect('"');
        std::string result;
        while (true) {
            if (at_end()) {
                fail("the file ended inside a string");
            }
            const char c = text_[pos_++];

            if (c == '"') {
                return result;  // the closing quote: the string is complete
            }
            // JSON does not allow raw control characters (like a line break)
            // inside a string. The cast to "unsigned char" is needed because
            // plain "char" may be negative for non-ASCII bytes.
            if (static_cast<unsigned char>(c) < 0x20) {
                --pos_;
                fail("control characters are not allowed inside a string");
            }
            if (c != '\\') {
                result.push_back(c);  // an ordinary character: keep it
                continue;
            }

            // A backslash starts an escape sequence such as \" or \n.
            if (at_end()) {
                fail("the file ended inside a string");
            }
            const char escaped = text_[pos_++];
            switch (escaped) {
                case '"':  result.push_back('"');  break;
                case '\\': result.push_back('\\'); break;
                case '/':  result.push_back('/');  break;
                case 'b':  result.push_back('\b'); break;
                case 'f':  result.push_back('\f'); break;
                case 'n':  result.push_back('\n'); break;
                case 'r':  result.push_back('\r'); break;
                case 't':  result.push_back('\t'); break;
                default:
                    --pos_;
                    fail("unsupported escape sequence in a string (\\u escapes are not supported)");
            }
        }
    }

    // Parses a JSON number following the official JSON grammar:
    //   -?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?
    // In words: an optional minus, then either a single 0 or a non-zero digit
    // followed by more digits, then an optional fraction (a dot and at least
    // one digit), then an optional exponent (e or E, an optional sign and at
    // least one digit). So "0.5", "-3", "1e-2" and "12.5E+3" are valid, while
    // "05", ".5", "5." and "+5" are not.
    //
    // The result is stored in "value": value.number always receives the number
    // as a double. In addition, when the token is a plain unsigned integer
    // (digits only), the exact integer is stored in value.uint_value, so that
    // integers such as goal_id are not rounded by the double.
    void parse_number(JsonValue& value) {
        const std::size_t start = pos_;
        bool plain_integer = true;  // stays true only for "digits only" tokens

        // Optional minus sign. A minus sign means the token is not an
        // unsigned integer.
        if (!at_end() && text_[pos_] == '-') {
            plain_integer = false;
            ++pos_;
        }
        if (at_end()) {
            fail("incomplete number");
        }

        // Integer part: a lone 0, or a non-zero digit followed by any digits.
        if (text_[pos_] == '0') {
            ++pos_;
        } else if (text_[pos_] >= '1' && text_[pos_] <= '9') {
            while (!at_end() && is_digit(text_[pos_])) {
                ++pos_;
            }
        } else {
            fail("invalid number");
        }

        // Optional fraction. A fraction means "not a plain integer", even for
        // "7.0": the user is asked to write whole numbers without a dot.
        if (!at_end() && text_[pos_] == '.') {
            plain_integer = false;
            ++pos_;
            if (at_end() || !is_digit(text_[pos_])) {
                fail("a digit is required after the decimal point");
            }
            while (!at_end() && is_digit(text_[pos_])) {
                ++pos_;
            }
        }

        // Optional exponent. Likewise "not a plain integer", even for "7e0".
        if (!at_end() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            plain_integer = false;
            ++pos_;
            if (!at_end() && (text_[pos_] == '+' || text_[pos_] == '-')) {
                ++pos_;
            }
            if (at_end() || !is_digit(text_[pos_])) {
                fail("a digit is required in the exponent");
            }
            while (!at_end() && is_digit(text_[pos_])) {
                ++pos_;
            }
        }

        // The grammar check above guarantees the token is a valid number, so
        // strtod can convert it. A huge exponent such as 1e999 overflows to
        // infinity, which we reject.
        const std::string token = text_.substr(start, pos_ - start);
        const double as_double = std::strtod(token.c_str(), nullptr);
        if (!std::isfinite(as_double)) {
            pos_ = start;
            fail("the number \"" + token + "\" is out of range");
        }
        value.number = as_double;

        // Exact unsigned integer: convert the digits by hand, one at a time,
        // checking before every step that the result still fits in 64 bits.
        // (std::strtoull would also work, but the manual loop makes the
        // overflow check explicit and independent of the platform.)
        if (plain_integer) {
            const std::uint64_t kMax = UINT64_MAX;  // 2^64 - 1 = 18446744073709551615
            std::uint64_t exact = 0;
            bool overflow = false;
            for (const char digit_char : token) {
                const std::uint64_t digit = static_cast<std::uint64_t>(digit_char - '0');
                // exact * 10 + digit must not exceed kMax. Rearranged so that
                // the check itself can never overflow:
                //     exact <= (kMax - digit) / 10
                if (exact > (kMax - digit) / 10) {
                    overflow = true;
                    break;
                }
                exact = exact * 10 + digit;
            }
            if (overflow) {
                value.is_uint_overflow = true;
            } else {
                value.is_plain_uint = true;
                value.uint_value = exact;
            }
        }
    }

    // True for the characters '0' to '9'.
    static bool is_digit(char c) { return c >= '0' && c <= '9'; }

    // Parses one value: a string, a number or null. Anything else (true,
    // false, arrays, nested objects) is rejected, because the input file never
    // needs them. Whether a null is acceptable for a particular field is
    // decided later, by the code that reads that field.
    JsonValue parse_value() {
        if (at_end()) {
            fail("the file ended where a value was expected");
        }
        JsonValue value;
        const char c = text_[pos_];
        if (c == '"') {
            value.is_string = true;
            value.text = parse_string();
        } else if (c == '-' || is_digit(c)) {
            parse_number(value);
        } else if (text_.compare(pos_, 4, "null") == 0) {
            // compare() returns 0 when the next four characters are "null".
            value.is_null = true;
            pos_ += 4;
        } else {
            fail("only strings, numbers and null are supported as values");
        }
        return value;
    }
};

// Everything the program needs to know, after the input file was read and
// checked. The rest of the program only ever looks at this struct, never at
// the raw JSON.
struct Settings {
    std::uint32_t goal_id = 0;         // mandatory in the file; written as "goal.id"
    double decay_rate = 0.0;           // see "THE INPUT FILE" at the top
    double certainty_threshold = 0.0;  // mandatory in the file
    std::uint64_t num_samples = 0;     // how many samples to generate
    std::uint64_t max_games = 0;       // mandatory in the file
    std::string dataset_file;          // path of the dataset output
};

// Reads a number field from the parsed input.
//   * If the field is present it must be a number, and its value is returned.
//   * A missing field is an error.
double get_number(const Fields& fields, const std::string& key) {
    const auto it = fields.find(key);  // "find" looks the key up in the map
    if (it == fields.end()) {          // end() means "not found"
        throw std::runtime_error("missing required field \"" + key + "\"");
    }
    if (it->second.is_null) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a number, but null was given");
    }
    if (it->second.is_string) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a number, but a string was given");
    }
    return it->second.number;
}

// Reads a required string field from the parsed input. It must not be empty.
std::string get_string(const Fields& fields, const std::string& key) {
    const auto it = fields.find(key);
    if (it == fields.end()) {
        throw std::runtime_error("missing required field \"" + key + "\"");
    }
    if (it->second.is_null) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a string, but null was given");
    }
    if (!it->second.is_string) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a string, but a number was given");
    }
    if (it->second.text.empty()) {
        throw std::runtime_error("the field \"" + key + "\" must not be empty");
    }
    return it->second.text;
}

// Reads a REQUIRED unsigned 32-bit integer field (used for goal_id).
//
// Unlike get_number() this does not go through a double, because a double
// is not an exact integer type. It uses the exact value the parser
// kept (JsonValue::uint_value) and accepts the full range 0 .. 2^32 - 1.
// Every other kind of value is an error with a message that says what is wrong:
//   * missing field                  -> "missing required field"
//   * null or a string               -> wrong type
//   * negative, fraction, exponent   -> "must be a whole number written as plain digits"
//   * larger than 2^32 - 1           -> out of range
std::uint32_t get_uint32(const Fields& fields, const std::string& key) {
    const auto it = fields.find(key);
    if (it == fields.end()) {
        throw std::runtime_error("missing required field \"" + key + "\"");
    }
    const JsonValue& value = it->second;
    if (value.is_null) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be an unsigned integer, but null was given");
    }
    if (value.is_string) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be an unsigned integer, but a string was given");
    }
    if (value.is_uint_overflow || (value.is_plain_uint && value.uint_value > UINT32_MAX)) {
        throw std::runtime_error("the field \"" + key +
                                 "\" is too large: the maximum is 4294967295 (2^32 - 1)");
    }
    if (!value.is_plain_uint) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a whole number between 0 and 4294967295, "
                                 "written as plain digits (no minus sign, decimal point or exponent)");
    }
    return static_cast<std::uint32_t>(value.uint_value);
}

// Turns a number from the file into a count. It must be a whole number
// between 1 and 2^53 (above 2^53 a double can no longer represent every whole
// number exactly, so larger values would silently be rounded).
std::uint64_t to_count(double value, const std::string& key) {
    // "!(value >= 1.0)" is written this way on purpose: it is also true when
    // value is NaN, which a plain "value < 1.0" would let through.
    if (!(value >= 1.0) || value != std::floor(value) ||
        value > 9007199254740992.0) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a whole number >= 1 (and at most 2^53)");
    }
    return static_cast<std::uint64_t>(value);
}

// Reads the input file, parses it and checks every field. Throws a
// std::runtime_error with a readable message if anything is wrong.
Settings load_settings(const std::string& path) {
    // ---- Read the whole file into one string --------------------------------
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("cannot open the file for reading");
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();  // copies the entire file into the buffer
    std::string text = buffer.str();

    // Some editors (notably on Windows) put an invisible UTF-8 "byte order
    // mark" (the three bytes EF BB BF) at the start of a file. It is not part
    // of the JSON, so remove it.
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);
    }

    // ---- Parse the text into fields ------------------------------------------
    FlatJsonParser parser(text);
    const Fields fields = parser.parse_object();

    // ---- Warn about unknown keys ---------------------------------------------
    // An unknown key is most likely a typo (for example "decay_rte"), and the
    // program would otherwise silently ignore it. A warning is printed, but
    // the program carries on.
    static const char* const known_keys[] = {"goal_id",      "decay_rate",
                                             "certainty_threshold",
                                             "num_samples",  "max_games",
                                             "dataset_file"};
    for (const auto& field : fields) {
        bool known = false;
        for (const char* key : known_keys) {
            if (field.first == key) {
                known = true;
            }
        }
        if (!known) {
            std::cerr << "[warn] ignoring unknown field \"" << field.first
                      << "\" in the input file\n";
        }
    }

    // ---- Read and check every field ------------------------------------------
    Settings settings;

    // goal_id: required, an unsigned 32-bit integer (0 .. 2^32 - 1), the size
    // Equinox stores it in. It is written to the dataset as "goal.id".
    settings.goal_id = get_uint32(fields, "goal_id");

    // decay_rate: required, between 0 and 1, both included.
    settings.decay_rate = get_number(fields, "decay_rate");
    if (settings.decay_rate < 0.0 || settings.decay_rate > 1.0) {
        throw std::runtime_error(
            "\"decay_rate\" must be between 0 and 1 (both included), got " +
            format_number(settings.decay_rate));
    }

    // certainty_threshold: required, at least 0 and strictly below 1.
    // Samples with a certainty less than or equal to it are discarded. It must
    // stay below 1 because the winning move always has certainty 1; with a
    // threshold of 1 or more, that sample would be discarded too.
    settings.certainty_threshold = get_number(fields, "certainty_threshold");
    if (settings.certainty_threshold < 0.0 || settings.certainty_threshold >= 1.0) {
        throw std::runtime_error(
            "\"certainty_threshold\" must be at least 0 and less than 1, got " +
            format_number(settings.certainty_threshold));
    }

    // num_samples: required, a whole number >= 1.
    settings.num_samples =
        to_count(get_number(fields, "num_samples"), "num_samples");

    // max_games: required, a whole number >= 1.
    settings.max_games =
        to_count(get_number(fields, "max_games"), "max_games");

    // dataset_file: required and non-empty.
    settings.dataset_file = get_string(fields, "dataset_file");

    return settings;
}

// =============================================================================
// Part 3: playing random games
// =============================================================================

// A board is 9 squares, counted row by row from the top left:
//     0 1 2
//     3 4 5
//     6 7 8
// A square holds 0 when empty, 1 when it has a piece of player 0 and 2 when
// it has a piece of player 1 (that is: player number + 1).
//
// std::array<std::uint8_t, 9> is a fixed-size array of nine small integers
// (uint8_t is an unsigned integer that takes 1 byte). Using a tiny type keeps
// boards small, and copying a board is cheap.
using Board = std::array<std::uint8_t, kSquares>;

// The eight winning lines: 3 rows, 3 columns and 2 diagonals. Each line lists
// the three squares that must belong to the same player.
constexpr int kLines[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8},   // rows
                              {0, 3, 6}, {1, 4, 7}, {2, 5, 8},   // columns
                              {0, 4, 8}, {2, 4, 6}};             // diagonals

// True if the given player (0 or 1) owns all three squares of some line.
bool has_won(const Board& board, int player) {
    const std::uint8_t mark = static_cast<std::uint8_t>(player + 1);
    for (const auto& line : kLines) {
        if (board[line[0]] == mark && board[line[1]] == mark &&
            board[line[2]] == mark) {
            return true;
        }
    }
    return false;
}

// One move of a game, remembered together with the board as it was before
// the move (that board is what the sample will describe).
struct Move {
    int player;          // who moved: 0 or 1
    int square;          // where they moved: 0..8
    Board board_before;  // the board right before this move was played
};

// Everything we need to know about a finished game.
struct GameResult {
    int winner = -1;        // 0 or 1, or -1 when the game was a draw
    int first_player = 0;   // which player moved first (0 or 1)
    std::vector<Move> moves;  // every move, in the order they were played
};

// Plays one complete game with purely random moves and returns what happened.
// "rng" is the random number generator, passed by reference so that every
// game continues the same random sequence instead of restarting it.
GameResult play_random_game(std::mt19937_64& rng) {
    GameResult result;
    result.moves.reserve(kSquares);  // a game has at most 9 moves: reserve the memory once

    Board board{};  // "{}" fills the whole board with 0, which means empty

    // Pick who starts: a uniformly random 0 or 1.
    int current = std::uniform_int_distribution<int>(0, 1)(rng);
    result.first_player = current;

    // A board has 9 squares, so a game lasts at most 9 turns.
    for (int turn = 0; turn < kSquares; ++turn) {
        // Collect the empty squares...
        int empty_squares[kSquares];
        int empty_count = 0;
        for (int s = 0; s < kSquares; ++s) {
            if (board[s] == 0) {
                empty_squares[empty_count++] = s;
            }
        }
        // ...and pick one of them, each with the same probability.
        const int chosen = empty_squares[std::uniform_int_distribution<int>(
            0, empty_count - 1)(rng)];

        // Remember the move together with the board BEFORE it is played,
        // then play it.
        result.moves.push_back(Move{current, chosen, board});
        board[chosen] = static_cast<std::uint8_t>(current + 1);

        // Did that move win the game? If so, stop playing.
        if (has_won(board, current)) {
            result.winner = current;
            break;
        }
        current = 1 - current;  // the other player is next (0 <-> 1)
    }
    // If the loop ended without a winner, the board is full: a draw, and
    // result.winner is still -1.
    return result;
}

// =============================================================================
// Part 4: turning a won game into samples
// =============================================================================

// One training sample. Only what differs between samples is stored; the fixed
// facts (rows, columns, ...) are added when the sample is written.
struct Sample {
    double certainty = 0.0;           // in (0, 1]
    int square = 0;                   // the square the winner played (0..8)
    std::array<int, kSquares> cells;  // kStateEmpty/Enemy/Friend per square
};

// Builds the sample for one move of the winner.
//   move       the move (with the board as it was before the move)
//   winner     which player won the game (0 or 1)
//   certainty  the certainty this sample gets
Sample encode_sample(const Move& move, int winner, double certainty) {
    // A move can only be played on an empty square, so this must hold. It is
    // checked on purpose, to catch a bug in this program instead of silently
    // writing wrong data. (std::logic_error is the standard way to report "the
    // programmer made a mistake", as opposed to bad user input.)
    if (move.board_before[move.square] != 0) {
        throw std::logic_error("internal error: a move was played on an occupied square");
    }

    Sample sample;
    sample.certainty = certainty;
    sample.square = move.square;

    // A square is a "friend" if it holds a piece of the winner (the player who
    // is moving), and an "enemy" if it holds a piece of the other player.
    const std::uint8_t friend_mark = static_cast<std::uint8_t>(winner + 1);
    for (int s = 0; s < kSquares; ++s) {
        const std::uint8_t cell = move.board_before[s];
        int state;
        if (cell == 0) {
            state = kStateEmpty;
        } else if (cell == friend_mark) {
            state = kStateFriend;  // a piece of the winner (the one moving)
        } else {
            state = kStateEnemy;   // a piece of the loser
        }
        // Remember what is on this square, from the winner's point of view.
        sample.cells[s] = state;
    }
    return sample;
}

// Turns a won game into samples, returned in the order the moves were played.
//
// Walking backwards from the winning move, the certainty starts at 1 and is
// multiplied by decay_rate after every winner move. A sample is dropped when
// its certainty is less than or equal to certainty_threshold (so a certainty
// of 0 is always dropped); every dropped sample is counted
// in "discarded" (which is passed by reference, so the caller sees the count).
//
// Example with decay_rate = 0.5 and a winner who made 3 moves:
//     winning (last) move       certainty 1
//     the move before it        certainty 0.5
//     the first winner move     certainty 0.25
// The loser's moves in between are skipped and do not use up any decay.
std::vector<Sample> make_samples(const GameResult& game, double decay_rate,
                                 double certainty_threshold,
                                 std::uint64_t& discarded) {
    std::vector<Sample> kept;
    double certainty = 1.0;

    // "i-- > 0" walks i from moves.size()-1 down to 0 (with an unsigned index
    // a plain "i >= 0" test would never become false).
    for (std::size_t i = game.moves.size(); i-- > 0;) {
        const Move& move = game.moves[i];
        if (move.player != game.winner) {
            continue;  // the loser's moves are never logged
        }

        // Keep the sample only if its certainty is strictly above the
        // threshold; anything less than or equal to it is discarded. The
        // threshold is never negative, so this single test also discards every
        // certainty of exactly 0 (which appears when decay_rate is 0, or
        // after many decays), even when the threshold itself is 0.
        if (certainty > certainty_threshold) {
            kept.push_back(encode_sample(move, game.winner, certainty));
        } else {
            ++discarded;
        }

        // The next (earlier) winner move is less certain.
        certainty *= decay_rate;
    }

    // We collected the samples from last move to first move; put them back
    // into the order the moves were played.
    std::reverse(kept.begin(), kept.end());
    return kept;
}

// =============================================================================
// Part 5: writing the output files
// =============================================================================

// Adds the concept fact [predicate, constant] to a list of JSON facts.
// "list" is the text collected so far; a comma is needed before every fact
// except the first.
void add_concept(std::string& list, int predicate, int constant) {
    if (!list.empty()) {
        list += ",";
    }
    list += "[" + std::to_string(predicate) + "," + std::to_string(constant) + "]";
}

// Adds the role fact [predicate, subject, object] to a list of JSON facts.
void add_role(std::string& list, int predicate, int subject, int object) {
    if (!list.empty()) {
        list += ",";
    }
    list += "[" + std::to_string(predicate) + "," + std::to_string(subject) + "," +
            std::to_string(object) + "]";
}

// Adds the facts that are the same for every board: what the squares, rows,
// columns, diagonals and lines are, and how they relate to each other.
void add_board_facts(std::string& concepts, std::string& roles) {
    // ---- Squares, and the four things each square is "on" -------------------
    for (int s = 0; s < kSquares; ++s) {
        const int row = s / kSide;     // 0 (top) .. 2 (bottom)
        const int column = s % kSide;  // 0 (left) .. 2 (right)

        // Squares on the same "\" diagonal have the same row - column, which
        // runs from -2 to 2; adding kSide - 1 shifts it to 0..4. Squares on
        // the same "/" diagonal have the same row + column, already 0..4.
        const int diagonal = row - column + (kSide - 1);
        const int anti_diagonal = row + column;

        const int square = kFirstSquare + s;
        add_concept(concepts, kSquare, square);
        add_role(roles, kOn, square, kFirstRow + row);
        add_role(roles, kOn, square, kFirstColumn + column);
        add_role(roles, kOn, square, kFirstDiagonal + diagonal);
        add_role(roles, kOn, square, kFirstAntiDiagonal + anti_diagonal);
    }

    // ---- Rows and columns, each a child of its line --------------------------
    for (int i = 0; i < kSide; ++i) {
        add_concept(concepts, kRow, kFirstRow + i);
        add_role(roles, kParent, kRowsLine, kFirstRow + i);

        add_concept(concepts, kColumn, kFirstColumn + i);
        add_role(roles, kParent, kColumnsLine, kFirstColumn + i);
    }

    // ---- Diagonals and anti-diagonals, each a child of its line --------------
    for (int i = 0; i < kDiagonals; ++i) {
        add_concept(concepts, kDiagonal, kFirstDiagonal + i);
        add_role(roles, kParent, kDiagonalsLine, kFirstDiagonal + i);

        add_concept(concepts, kAntiDiagonal, kFirstAntiDiagonal + i);
        add_role(roles, kParent, kAntiDiagonalsLine, kFirstAntiDiagonal + i);
    }

    // ---- The four lines ------------------------------------------------------
    add_concept(concepts, kLine, kRowsLine);
    add_concept(concepts, kLine, kColumnsLine);
    add_concept(concepts, kLine, kDiagonalsLine);
    add_concept(concepts, kLine, kAntiDiagonalsLine);

    // "Perpendicular" goes both ways, so each pair is written twice.
    add_role(roles, kPerpendicular, kRowsLine, kColumnsLine);
    add_role(roles, kPerpendicular, kColumnsLine, kRowsLine);
    add_role(roles, kPerpendicular, kDiagonalsLine, kAntiDiagonalsLine);
    add_role(roles, kPerpendicular, kAntiDiagonalsLine, kDiagonalsLine);
}

// Writes one element of the "samples" array on one line. The file is written
// as the program goes, so a huge num_samples does not need a huge amount of
// memory. "first" is true for the first sample, which needs no comma before it.
void write_sample(std::ostream& out, const Sample& sample, bool first) {
    std::string concepts;  // text inside "concepts": [ ... ]
    std::string roles;     // text inside "roles": [ ... ]
    add_board_facts(concepts, roles);

    // ---- The facts that depend on this board ---------------------------------
    int piece = kFirstPiece;  // the constant the next piece will get
    for (int s = 0; s < kSquares; ++s) {
        const int square = kFirstSquare + s;
        if (sample.cells[s] == kStateEmpty) {
            add_concept(concepts, kEmpty, square);
            continue;  // no piece here
        }
        add_concept(concepts, sample.cells[s] == kStateFriend ? kFriend : kEnemy, piece);
        add_role(roles, kOccupies, piece, square);
        ++piece;
    }

    // Equinox rejects an integer certainty, and format_number writes 1.0 as
    // "1". Add ".0" when the text has neither a decimal point nor an exponent.
    std::string certainty = format_number(sample.certainty);
    if (certainty.find_first_of(".e") == std::string::npos) {
        certainty += ".0";
    }

    if (!first) {
        out << ",\n";
    }
    out << "    {\"state\": {\"concepts\": [" << concepts << "], \"roles\": [" << roles
        << "]}, \"goal\": [" << (kFirstSquare + sample.square)
        << "], \"certainty\": " << certainty << "}";
}

// =============================================================================
// Part 6: statistics and the main program
// =============================================================================

// Counters that are updated while the program runs and shown in the progress
// lines and the final summary.
struct Stats {
    std::uint64_t games_played = 0;
    std::uint64_t draws = 0;
    std::uint64_t wins_by_first_mover = 0;
    std::uint64_t wins_by_second_mover = 0;
    std::uint64_t samples_written = 0;
    std::uint64_t discarded_by_certainty = 0;  // dropped: certainty <= threshold
    std::uint64_t truncated = 0;               // dropped: dataset was already full
};

// Formats "part / whole" as a percentage with one decimal, e.g. "42.5%".
// Returns "0.0%" when whole is 0, to avoid dividing by zero.
std::string percent(std::uint64_t part, std::uint64_t whole) {
    char buffer[32];
    const double value =
        whole == 0 ? 0.0 : 100.0 * static_cast<double>(part) / static_cast<double>(whole);
    std::snprintf(buffer, sizeof buffer, "%.1f%%", value);
    return std::string(buffer);
}

// The real program. It returns the exit code (see "EXIT CODES" at the top).
// It is a separate function so that main() can wrap it in a single
// try/catch for any unexpected error.
int run(const std::string& input_path) {
    using Clock = std::chrono::steady_clock;  // a clock that never jumps backwards
    const auto start_time = Clock::now();

    // ---- 1. Read and validate the input file -------------------------------
    Settings settings;
    try {
        settings = load_settings(input_path);
    } catch (const std::exception& error) {
        std::cerr << "[error] invalid input file '" << input_path
                  << "': " << error.what() << "\n";
        return 1;
    }

    // Echo the settings, so the log shows exactly what this run used.
    std::clog << "[info] settings:\n"
              << "[info]   goal_id             = " << settings.goal_id << "\n"
              << "[info]   decay_rate          = " << format_number(settings.decay_rate) << "\n"
              << "[info]   certainty_threshold = " << format_number(settings.certainty_threshold) << "\n"
              << "[info]   num_samples         = " << settings.num_samples << "\n"
              << "[info]   max_games           = " << settings.max_games << "\n";
    std::clog << "[info]   dataset_file        = " << settings.dataset_file << "\n";

    // ---- 2. Open the output files before doing any work ---------------------
    // So a wrong path is reported immediately, not after a long run.
    // std::ios::trunc means "if the file already exists, empty it first".
    std::ofstream dataset_out(settings.dataset_file, std::ios::out | std::ios::trunc);
    if (!dataset_out) {
        std::cerr << "[error] cannot open '" << settings.dataset_file
                  << "' for writing\n";
        return 1;
    }

    // ---- 4. Set up the random number generator -----------------------------
    // std::mt19937_64 is a high quality pseudo-random generator (the
    // "Mersenne Twister"). It must be given a starting value, called the seed.
    // The seed comes from std::random_device (the operating system's source
    // of randomness); eight of its values are mixed together by std::seed_seq
    // so that the games differ on every run. (On a few very old platforms
    // std::random_device is not truly random; modern Linux, macOS and Windows
    // compilers are fine.)
    std::random_device device;
    std::seed_seq seed{device(), device(), device(), device(),
                       device(), device(), device(), device()};
    std::mt19937_64 rng(seed);

    // ---- 5. Play games until the dataset is full ---------------------------
    Stats stats;
    bool cap_reached = false;        // becomes true if max_games stops the run
    auto last_report = Clock::now(); // when the last progress line was printed

    // Write everything that comes before the samples. The samples are added as
    // they come, and the brackets are closed in step 6.
    dataset_out << "{\n  \"goal\": {\"id\": " << settings.goal_id
                << ", \"arity\": 1},\n  \"samples\": [\n";

    std::clog << "[info] playing games...\n";
    while (stats.samples_written < settings.num_samples) {
        // Stop if the safety cap on the number of games has been reached.
        if (stats.games_played >= settings.max_games) {
            cap_reached = true;
            break;
        }

        const GameResult game = play_random_game(rng);
        ++stats.games_played;

        if (game.winner < 0) {
            ++stats.draws;  // drawn games produce no samples
        } else {
            // Count who won: the player who moved first or the other one.
            if (game.winner == game.first_player) {
                ++stats.wins_by_first_mover;
            } else {
                ++stats.wins_by_second_mover;
            }

            // Turn the winner's moves into samples (certainty and the
            // certainty_threshold filter are applied inside make_samples).
            std::vector<Sample> samples =
                make_samples(game, settings.decay_rate, settings.certainty_threshold,
                             stats.discarded_by_certainty);

            // The last game may produce more samples than are still needed.
            // Keep the LAST ones (the ones closest to the win, with the
            // highest certainty) and drop the earliest, so the dataset ends
            // with exactly num_samples samples.
            const std::uint64_t remaining = settings.num_samples - stats.samples_written;
            if (samples.size() > remaining) {
                const std::size_t surplus = samples.size() - static_cast<std::size_t>(remaining);
                stats.truncated += surplus;
                samples.erase(samples.begin(),
                              samples.begin() + static_cast<std::ptrdiff_t>(surplus));
            }

            // Write the samples to the file.
            for (const Sample& sample : samples) {
                write_sample(dataset_out, sample, stats.samples_written == 0);
                ++stats.samples_written;
            }
        }

        // Print a progress line, but at most once every two seconds so long
        // runs show that they are alive without flooding the terminal.
        const auto now = Clock::now();
        if (now - last_report >= std::chrono::seconds(2)) {
            last_report = now;
            std::clog << "[info] progress: " << stats.games_played << " games ("
                      << stats.draws << " draws), " << stats.samples_written << " / "
                      << settings.num_samples << " samples ("
                      << percent(stats.samples_written, settings.num_samples)
                      << "), " << stats.discarded_by_certainty
                      << " discarded by certainty\n";
        }
    }

    // ---- 6. Finish the dataset file ----------------------------------------
    // Close the "samples" array and the top-level object. The elements were
    // written without a trailing newline, so add one first when at least one
    // sample exists.
    dataset_out << (stats.samples_written == 0 ? "  ]\n}\n" : "\n  ]\n}\n");
    dataset_out.close();
    if (!dataset_out) {
        std::cerr << "[error] failed while writing '" << settings.dataset_file << "'\n";
        return 1;
    }

    // ---- 7. Report -----------------------------------------------------------
    const double seconds =
        std::chrono::duration<double>(Clock::now() - start_time).count();
    const std::uint64_t decisive = stats.wins_by_first_mover + stats.wins_by_second_mover;

    // If the cap stopped the run, say so loudly on cerr. The samples that were
    // collected are still in the file, but there are fewer than requested.
    if (cap_reached) {
        std::cerr << "[error] reached max_games (" << settings.max_games
                  << ") with only " << stats.samples_written << " of "
                  << settings.num_samples << " samples collected\n"
                  << "[warn] '" << settings.dataset_file
                  << "' contains fewer samples than requested\n";
        // Equinox refuses a dataset without any sample.
        if (stats.samples_written == 0) {
            std::cerr << "[warn] it has no samples, so Equinox cannot load it\n";
        }
    }

    // The final summary goes to cout.
    std::cout << "---------------------------------------------\n"
              << "Haunt summary\n"
              << "---------------------------------------------\n"
              << "goal_id               : " << settings.goal_id << "\n"
              << "games played          : " << stats.games_played << "\n"
              << "  decisive games      : " << decisive << " ("
              << percent(decisive, stats.games_played) << ")\n"
              << "    won by 1st mover  : " << stats.wins_by_first_mover << "\n"
              << "    won by 2nd mover  : " << stats.wins_by_second_mover << "\n"
              << "  draws (no samples)  : " << stats.draws << " ("
              << percent(stats.draws, stats.games_played) << ")\n"
              << "samples written       : " << stats.samples_written << " / "
              << settings.num_samples << "\n"
              << "samples discarded     : " << stats.discarded_by_certainty
              << " (certainty <= certainty_threshold)\n"
              << "samples cut at the end: " << stats.truncated
              << " (dataset was already full)\n"
              << "time                  : " << format_number(std::round(seconds * 1000.0) / 1000.0)
              << " s\n"
              << "dataset file          : " << settings.dataset_file << "\n";

    return cap_reached ? 2 : 0;
}

}  // namespace

// The entry point of the program. argc is the number of command-line words
// (including the program's own name) and argv holds those words. We expect
// exactly one extra word: the path of the input JSON file.
int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: " << (argc > 0 ? argv[0] : "haunt") << " <input.json>\n";
        return 1;
    }
    // Any error that nothing else caught ends up here, so the program prints a
    // readable message and exits with code 1 instead of crashing.
    try {
        return run(argv[1]);
    } catch (const std::exception& error) {
        std::cerr << "[error] unexpected failure: " << error.what() << "\n";
        return 1;
    }
}
