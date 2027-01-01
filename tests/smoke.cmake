# =============================================================================
# tests/smoke.cmake - cross-platform smoke test for Haunt
# =============================================================================
#
# Written in CMake's own scripting language so it runs identically on Windows,
# macOS and Linux. It is started by CTest (see add_test in CMakeLists.txt) as:
#
#   cmake -DHAUNT=<path to haunt> -DWORKDIR=<scratch dir> -P tests/smoke.cmake
#
# It checks that
#   * a normal run writes exactly num_samples samples, with the goal id (at the
#     largest uint32 value) and arity 1,
#   * every sample has the fixed board facts, a consistent board, a goal on an
#     empty square and a floating point certainty,
#   * certainty_threshold discards samples,
#   * reaching max_games gives exit code 2 and still writes the file,
#   * a missing or invalid field gives exit code 1.
# =============================================================================

cmake_minimum_required(VERSION 3.17)

if(NOT HAUNT OR NOT WORKDIR)
    message(FATAL_ERROR "Pass -DHAUNT=<exe> and -DWORKDIR=<dir>")
endif()

# Start from a clean directory so old output cannot hide a failure.
file(REMOVE_RECURSE "${WORKDIR}")
file(MAKE_DIRECTORY "${WORKDIR}")
set(dataset "${WORKDIR}/dataset.json")

# The fields of a valid input file. Each value is JSON text.
set(fields goal_id decay_rate certainty_threshold num_samples max_games dataset_file)
set(ok_goal_id 4294967295)
set(ok_decay_rate 0.5)
set(ok_certainty_threshold 0)
set(ok_num_samples 200)
set(ok_max_games 100000)
set(ok_dataset_file "\"${dataset}\"")

# run(<expected exit code> [<field> <value>]...)
# Writes a valid input file with the given fields replaced (the value "omit"
# leaves a field out), runs Haunt and checks its exit code.
function(run expected)
    set(changes ${ARGN})
    while(changes)
        list(GET changes 0 key)
        list(GET changes 1 value)
        list(REMOVE_AT changes 0 1)
        set(ok_${key} "${value}")
    endwhile()

    set(body "")
    set(separator "")
    foreach(key IN LISTS fields)
        if(NOT ok_${key} STREQUAL "omit")
            string(APPEND body "${separator}\"${key}\": ${ok_${key}}")
            set(separator ", ")
        endif()
    endforeach()
    file(WRITE "${WORKDIR}/input.json" "{${body}}\n")
    file(REMOVE "${dataset}")

    execute_process(
        COMMAND "${HAUNT}" "${WORKDIR}/input.json"
        RESULT_VARIABLE exit_code
        OUTPUT_QUIET
        ERROR_QUIET)
    if(NOT exit_code STREQUAL expected)
        message(FATAL_ERROR
            "expected exit code ${expected}, got '${exit_code}' for input {${body}}")
    endif()
endfunction()

# Reads the dataset. [ and ] are replaced by < and > because CMake treats
# square brackets specially inside lists.
function(read_samples out_text out_samples)
    file(READ "${dataset}" text)
    string(REPLACE "[" "<" text "${text}")
    string(REPLACE "]" ">" text "${text}")
    string(REGEX MATCHALL "{\"state\": [^\n]*" samples "${text}")
    set(${out_text} "${text}" PARENT_SCOPE)
    set(${out_samples} "${samples}" PARENT_SCOPE)
endfunction()

# ---- The facts that are the same in every sample -----------------------------
set(concepts "")
set(roles "")
foreach(s RANGE 8)
    math(EXPR row "9 + ${s} / 3")
    math(EXPR column "12 + ${s} % 3")
    math(EXPR diagonal "15 + ${s} / 3 - ${s} % 3 + 2")
    math(EXPR anti "20 + ${s} / 3 + ${s} % 3")
    list(APPEND concepts "<0,${s}>")
    list(APPEND roles "<9,${s},${row}>" "<9,${s},${column}>"
                      "<9,${s},${diagonal}>" "<9,${s},${anti}>")
endforeach()
foreach(i RANGE 2)
    math(EXPR row "9 + ${i}")
    math(EXPR column "12 + ${i}")
    list(APPEND concepts "<1,${row}>" "<2,${column}>")
    list(APPEND roles "<11,25,${row}>" "<11,26,${column}>")
endforeach()
foreach(i RANGE 4)
    math(EXPR diagonal "15 + ${i}")
    math(EXPR anti "20 + ${i}")
    list(APPEND concepts "<3,${diagonal}>" "<4,${anti}>")
    list(APPEND roles "<11,27,${diagonal}>" "<11,28,${anti}>")
endforeach()
list(APPEND concepts "<5,25>" "<5,26>" "<5,27>" "<5,28>")
list(APPEND roles "<12,25,26>" "<12,26,25>" "<12,27,28>" "<12,28,27>")
string(REPLACE ";" "," concepts "${concepts}")
string(REPLACE ";" "," roles "${roles}")
set(prefix "{\"state\": {\"concepts\": <${concepts}")

# ---- A normal run ------------------------------------------------------------
run(0)
read_samples(text samples)

string(FIND "${text}" "\"goal\": {\"id\": 4294967295, \"arity\": 1}" found)
if(found EQUAL -1)
    message(FATAL_ERROR "the dataset does not have the expected goal id and arity")
endif()
list(LENGTH samples count)
if(NOT count EQUAL 200)
    message(FATAL_ERROR "expected 200 samples, found ${count}")
endif()

foreach(sample IN LISTS samples)
    string(FIND "${sample}" "${prefix}" at_start)
    string(FIND "${sample}" "\"roles\": <${roles}" has_roles)
    if(NOT at_start EQUAL 0 OR has_roles EQUAL -1)
        message(FATAL_ERROR "wrong fixed board facts: ${sample}")
    endif()

    # The goal is one square, and that square must be empty.
    if(NOT sample MATCHES "\"goal\": <([0-8])>, \"certainty\": (1\\.0|0\\.[0-9]+)}")
        message(FATAL_ERROR "bad goal or certainty: ${sample}")
    endif()
    set(goal ${CMAKE_MATCH_1})
    string(FIND "${sample}" "<8,${goal}>" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "the goal square ${goal} is not empty: ${sample}")
    endif()

    # Every square is empty or holds the next piece, numbered from 29.
    set(piece 29)
    set(friends 0)
    set(enemies 0)
    foreach(s RANGE 8)
        string(FIND "${sample}" "<8,${s}>" empty)
        if(NOT empty EQUAL -1)
            continue()
        endif()
        string(FIND "${sample}" "<10,${piece},${s}>" occupies)
        if(occupies EQUAL -1)
            message(FATAL_ERROR "square ${s} is neither empty nor occupied: ${sample}")
        endif()
        string(FIND "${sample}" "<6,${piece}>" is_friend)
        string(FIND "${sample}" "<7,${piece}>" is_enemy)
        if(NOT is_friend EQUAL -1 AND is_enemy EQUAL -1)
            math(EXPR friends "${friends} + 1")
        elseif(is_friend EQUAL -1 AND NOT is_enemy EQUAL -1)
            math(EXPR enemies "${enemies} + 1")
        else()
            message(FATAL_ERROR "piece ${piece} needs exactly one owner: ${sample}")
        endif()
        math(EXPR piece "${piece} + 1")
    endforeach()

    # Players alternate, so the loser is level or one piece ahead.
    math(EXPR lead "${enemies} - ${friends}")
    if(NOT lead EQUAL 0 AND NOT lead EQUAL 1)
        message(FATAL_ERROR "impossible piece counts: ${sample}")
    endif()
endforeach()

# ---- certainty_threshold: 0.5 keeps only the winning moves -------------------
run(0 certainty_threshold 0.5 num_samples 20)
read_samples(text samples)
string(REGEX MATCHALL "\"certainty\": 1\\.0}" winning "${text}")
list(LENGTH samples count)
list(LENGTH winning winning_count)
if(NOT count EQUAL 20 OR NOT winning_count EQUAL 20)
    message(FATAL_ERROR "certainty_threshold did not discard the earlier moves")
endif()

# ---- max_games: one game cannot give 1000 samples ----------------------------
run(2 max_games 1 num_samples 1000)
if(NOT EXISTS "${dataset}")
    message(FATAL_ERROR "no dataset was written when max_games was reached")
endif()

# ---- Invalid input must be rejected ------------------------------------------
foreach(key IN LISTS fields)
    run(1 ${key} omit)
endforeach()
foreach(value -7 7.5 7e0 [=["7"]=] null 4294967296 18446744073709551616)
    run(1 goal_id "${value}")
endforeach()
run(1 decay_rate 1.5)
run(1 certainty_threshold 1)
run(1 num_samples 0)
run(1 max_games 0)
run(1 dataset_file [=[""]=])

message(STATUS "smoke test passed")
