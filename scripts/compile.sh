#!/usr/bin/env sh
# compile.sh - compile a Mini-Lang source file to Three-Address Code.
#
#   usage: scripts/compile.sh input.src [-o out.tac] [other mlc options]
#   e.g.   scripts/compile.sh tests/06_while_sum.src -o out.tac
#
# Builds the compiler first if needed. Exit status is mlc's:
#   0 = success, 1 = compilation errors, 2 = usage / I/O error.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
[ -x "$ROOT/bin/mlc" ] || make -s -C "$ROOT" all >&2
exec "$ROOT/bin/mlc" "$@"
