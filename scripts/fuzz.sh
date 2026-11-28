#!/usr/bin/env bash
# fuzz.sh - robustness check: the tools must never crash.
#   1. N random character streams fed to mlc (must exit 0, 1 or 2);
#   2. N random well-typed programs (seeds 1..N) that must compile (exit 0)
#      and run with exit 0 or 3 (3 = runtime error such as division by 0).
#   usage: scripts/fuzz.sh [N]     (default 300; needs python3)
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT" && make -s all || exit 2
N=${1:-300}
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
for i in $(seq 1 "$N"); do
    head -c 400 /dev/urandom | tr -dc 'a-z0-9(){};=<>!&|+*/% \n-' > "$TMP/r.src"
    bin/mlc "$TMP/r.src" -o "$TMP/r.tac" >/dev/null 2>&1
    rc=$?
    if [ "$rc" -gt 2 ]; then cp "$TMP/r.src" fuzz-crash.src; echo "crash (exit $rc), input saved to fuzz-crash.src"; exit 1; fi
done
echo "random streams: $N/$N handled without crashing"
for i in $(seq 1 "$N"); do
    python3 tests/fuzz/gen_programs.py "$i" > "$TMP/v.src"
    if ! bin/mlc "$TMP/v.src" -o "$TMP/v.tac" 2>"$TMP/err"; then echo "seed $i: valid program rejected"; cat "$TMP/err"; exit 1; fi
    bin/mlrun "$TMP/v.tac" >/dev/null 2>&1
    rc=$?
    if [ "$rc" != 0 ] && [ "$rc" != 3 ]; then echo "seed $i: mlrun exit $rc"; exit 1; fi
done
echo "generated programs: $N/$N compiled and ran"
