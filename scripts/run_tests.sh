#!/usr/bin/env bash
# run_tests.sh - end-to-end test harness for the Mini-Lang compiler.
#
# For every tests/NAME.src the harness decides what is expected from the
# files that sit next to it:
#
#   NAME.cerr  -> negative compile test: mlc must exit 1 and its stderr
#                 must match NAME.cerr exactly (diagnostics, line/col).
#   NAME.tac   -> expected TAC: the emitted code must match exactly.
#   NAME.out   -> expected program output of mlrun.
#   NAME.rerr  -> expected runtime error: mlrun must exit 3 and its
#                 stderr must match NAME.rerr.
#
# Actual results are written to tests/out/. Use --update to regenerate
# the expected .tac / .cerr / .rerr files from the current compiler
# (review the diff before committing!).
#
#   usage: scripts/run_tests.sh [--update] [-v] [test-name-filter]
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

UPDATE=0
VERBOSE=0
FILTER=""
for arg in "$@"; do
    case "$arg" in
        --update) UPDATE=1 ;;
        -v) VERBOSE=1 ;;
        *) FILTER=$arg ;;
    esac
done

make -s all || exit 2
OUT=tests/out
mkdir -p "$OUT"

pass=0
fail=0
failed_names=()

check() { # check <description> <expected-file> <actual-file>
    if [ "$UPDATE" = 1 ]; then cp "$3" "$2"; return 0; fi
    if diff -u "$2" "$3" > "$3.diff"; then
        rm -f "$3.diff"
        return 0
    fi
    echo "    $1 differs:"
    sed 's/^/      /' "$3.diff" | head -20
    return 1
}

for src in tests/*.src; do
    name=$(basename "$src" .src)
    case "$name" in *"$FILTER"*) ;; *) continue ;; esac
    base=tests/$name
    ok=1
    kind="run"

    ./bin/mlc "$src" -o "$OUT/$name.tac" 2> "$OUT/$name.cerr"
    crc=$?

    if [ -f "$base.cerr" ]; then
        kind="compile-error"
        [ "$crc" = 1 ] || { echo "    expected mlc to exit 1, got $crc"; ok=0; }
        check "diagnostics" "$base.cerr" "$OUT/$name.cerr" || ok=0
    elif [ "$crc" != 0 ]; then
        echo "    mlc failed unexpectedly (exit $crc):"
        sed 's/^/      /' "$OUT/$name.cerr"
        ok=0
    else
        if [ -f "$base.tac" ] || [ "$UPDATE" = 1 ]; then
            check "TAC" "$base.tac" "$OUT/$name.tac" || ok=0
        fi
        ./bin/mlrun "$OUT/$name.tac" > "$OUT/$name.out" 2> "$OUT/$name.rerr"
        rrc=$?
        if [ -f "$base.rerr" ]; then
            kind="runtime-error"
            [ "$rrc" = 3 ] || { echo "    expected mlrun to exit 3, got $rrc"; ok=0; }
            check "runtime error" "$base.rerr" "$OUT/$name.rerr" || ok=0
        elif [ "$rrc" != 0 ]; then
            echo "    mlrun failed unexpectedly (exit $rrc):"
            sed 's/^/      /' "$OUT/$name.rerr"
            ok=0
        fi
        if [ -f "$base.out" ]; then
            # program output is never auto-updated: it is the specification
            if diff -u "$base.out" "$OUT/$name.out" > "$OUT/$name.out.diff"; then
                rm -f "$OUT/$name.out.diff"
            else
                echo "    program output differs:"
                sed 's/^/      /' "$OUT/$name.out.diff" | head -20
                ok=0
            fi
        else
            echo "    missing expected output $base.out"
            ok=0
        fi
    fi

    if [ "$ok" = 1 ]; then
        pass=$((pass + 1))
        printf 'PASS  %-28s (%s)\n' "$name" "$kind"
        [ "$VERBOSE" = 1 ] && [ -s "$OUT/$name.cerr" ] && sed 's/^/      /' "$OUT/$name.cerr"
    else
        fail=$((fail + 1))
        failed_names+=("$name")
        printf 'FAIL  %-28s (%s)\n' "$name" "$kind"
    fi
done

total=$((pass + fail))
echo
if [ "$UPDATE" = 1 ]; then
    echo "expected files updated for $total test(s); review with 'git diff tests/'"
    exit 0
fi
echo "end-to-end tests: $pass/$total passed"
if [ "$fail" -gt 0 ]; then
    echo "failed: ${failed_names[*]}"
    exit 1
fi
