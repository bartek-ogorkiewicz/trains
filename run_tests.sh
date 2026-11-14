#!/usr/bin/env bash
# Runs all tests for trains.h.
#
# Usage:  ./run_tests.sh [directory containing trains.h]
#         (default: the directory of this script)
#
# Steps:
#   1. build the test suite with the official flags (two translation units)
#   2. run it
#   3. rebuild with AddressSanitizer + UBSan and run again
#   4. check that the header alone compiles without warnings (-Werror)
#   5. build trains_example.cpp (if present) and compare its output with the
#      expected output from the assignment

set -u

HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "${1:-$HERE}" && pwd)"
CXX="${CXX:-g++}"
FLAGS="-Wall -Wextra -O2 -std=c++23"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

if [[ ! -f "$SRC/trains.h" ]]; then
    echo "trains.h not found in $SRC"
    exit 2
fi

status=0
pass() { echo "  OK   $1"; }
fail() { echo "  FAIL $1"; status=1; }

echo "== 1. Build (official flags) =="
if $CXX $FLAGS -I"$SRC" "$HERE/trains_test.cpp" "$HERE/trains_test_tu2.cpp" \
        -o "$TMP/trains_test" 2> "$TMP/build.log"; then
    pass "compiled"
    if [[ -s "$TMP/build.log" ]]; then
        echo "  (compiler warnings:)"; sed 's/^/    /' "$TMP/build.log"
    fi
else
    fail "compilation – first errors:"
    grep -E "error|static assertion|note: .*'" "$TMP/build.log" | head -40 | sed 's/^/    /'
    exit 1
fi

echo "== 2. Run =="
if "$TMP/trains_test"; then pass "runtime tests"; else fail "runtime tests"; fi

echo "== 3. Sanitizers (address, undefined) =="
if $CXX -Wall -Wextra -O1 -g -std=c++23 -fsanitize=address,undefined \
        -fno-omit-frame-pointer -I"$SRC" \
        "$HERE/trains_test.cpp" "$HERE/trains_test_tu2.cpp" \
        -o "$TMP/trains_test_san" 2> "$TMP/san_build.log"; then
    if ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
            "$TMP/trains_test_san" > "$TMP/san_run.log" 2>&1; then
        pass "no memory errors / undefined behaviour"
    else
        fail "sanitizer run:"; tail -40 "$TMP/san_run.log" | sed 's/^/    /'
    fi
else
    echo "  SKIP sanitizers not available"
fi

echo "== 4. Header warnings (-Wall -Wextra -Wpedantic -Werror) =="
printf '#include "trains.h"\nint main() {}\n' > "$TMP/only_header.cpp"
if $CXX -Wall -Wextra -Wpedantic -Werror -O2 -std=c++23 -I"$SRC" \
        "$TMP/only_header.cpp" -o "$TMP/only_header" 2> "$TMP/warn.log"; then
    pass "header compiles cleanly"
else
    fail "header produces warnings:"; head -30 "$TMP/warn.log" | sed 's/^/    /'
fi

echo "== 5. Official example =="
EXAMPLE=""
for f in "$SRC/trains_example.cpp" "$HERE/trains_example.cpp"; do
    [[ -f "$f" ]] && { EXAMPLE="$f"; break; }
done
if [[ -z "$EXAMPLE" ]]; then
    echo "  SKIP trains_example.cpp not found"
else
    T=$'\t'
    cat > "$TMP/expected.out" <<EOF
[2 klasa, miejsca: 60]
[restauracyjny, miejsca: 32]

Wagon nr 1 [1 klasa, miejsca: 54]
Wagon nr 2 [1 klasa, miejsca: 54]
Wagon pusty

EU07-005 (uciąg: 3)
brak lokomotywy

Skład: EU07-005 (uciąg: 3)
${T}Wagon nr 11 [1 klasa, miejsca: 54]
${T}Wagon nr 12 [2 klasa, miejsca: 80]
${T}Wagon nr 18 [1 klasa, miejsca: 54]
Skład: brak lokomotywy

Skład: EU07-001 (uciąg: 8)
${T}Wagon nr 20 [2 klasa, miejsca: 80]
${T}Wagon nr 21 [2 klasa, miejsca: 80]
${T}Wagon nr 22 [2 klasa, miejsca: 80]
${T}Wagon nr 27 [restauracyjny, miejsca: 32]
Skład: SM42-100 (uciąg: 2)
${T}Wagon nr 28 [sypialny, miejsca: 30]
Skład: brak lokomotywy
EOF
    if $CXX $FLAGS -I"$SRC" "$EXAMPLE" -o "$TMP/example" 2> "$TMP/ex_build.log"; then
        if "$TMP/example" > "$TMP/example.out"; then
            if diff "$TMP/expected.out" "$TMP/example.out" > "$TMP/diff.log"; then
                pass "example output matches"
            else
                fail "example output differs (< expected, > actual):"
                sed 's/^/    /' "$TMP/diff.log" | cat -A | sed 's/\$$//' | head -40
            fi
        else
            fail "example crashed or an assertion failed"
        fi
    else
        fail "example does not compile:"; head -30 "$TMP/ex_build.log" | sed 's/^/    /'
    fi
fi

echo
if [[ $status -eq 0 ]]; then echo "ALL STEPS PASSED"; else echo "SOME STEPS FAILED"; fi
exit $status
