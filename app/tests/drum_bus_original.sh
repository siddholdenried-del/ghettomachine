#!/bin/sh
# Check the complete hosted include closure, not just filenames in a symbol table.
set -eu
cd "$(dirname "$0")/../.."
d="$(mktemp -d)"
trap 'rm -rf "$d"' EXIT HUP INT TERM
cc="${CC:-cc}"
deps="$("$cc" -MM app/v3/drum_bus.c app/v3/macro.c app/v3/trial.c)"
if printf '%s\n' "$deps" | grep -Ei '(^|/)(x0x[^ /]*|fastmath\.h|drum808[^ /]*|drum909[^ /]*)'; then
    echo 'FAIL: drum bus consumes legacy DSP source' >&2
    exit 1
fi
"$cc" -std=c99 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all \
    app/tests/drum_bus_original.c app/v3/drum_bus.c app/v3/macro.c app/v3/kit_math.c -lm -o "$d/test"
"$d/test"
