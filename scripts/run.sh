#!/usr/bin/env sh
# run.sh - execute a Three-Address Code file with the TAC interpreter.
#
#   usage: scripts/run.sh out.tac [--trace] [--vars] [--max-steps N]
#
# Exit status: 0 = success, 2 = malformed TAC, 3 = runtime error.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
[ -x "$ROOT/bin/mlrun" ] || make -s -C "$ROOT" all >&2
exec "$ROOT/bin/mlrun" "$@"
