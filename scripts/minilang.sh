#!/usr/bin/env sh
# minilang.sh - compile and run a Mini-Lang program in one step, keeping
# the artifact of every stage (like the table in the project slides):
#
#   usage: scripts/minilang.sh program.src [output-dir]
#
#   output-dir/tokens.json    lexical analysis
#   output-dir/ast.json       syntactic analysis (annotated by semantics)
#   output-dir/semantic.json  symbol table and error counters
#   output-dir/program.tac    code generation
#   output-dir/output.txt     execution result
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
[ -n "$1" ] || { echo "usage: $0 program.src [output-dir]" >&2; exit 2; }
SRC=$1
OUT=${2:-build/$(basename "$SRC" .src)}
[ -x "$ROOT/bin/mlc" ] && [ -x "$ROOT/bin/mlrun" ] || make -s -C "$ROOT" all >&2
mkdir -p "$OUT"
"$ROOT/bin/mlc" "$SRC" --emit-dir "$OUT" --summary
echo "--- running $OUT/program.tac ---" >&2
set +e
"$ROOT/bin/mlrun" "$OUT/program.tac" | tee "$OUT/output.txt"
STATUS=$?
echo "--- artifacts written to $OUT/ ---" >&2
exit $STATUS
