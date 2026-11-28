#!/bin/sh
# Compile BongMaster with no X0X files, then test its real DSP with sanitizers.
set -eu
cd "$(dirname "$0")/../.."
d="$(mktemp -d)"
trap 'rm -rf "$d"' EXIT HUP INT TERM
for file in master.c master.h master_math.h gm_ram.h bong_param.h; do
    cp "app/dsp/$file" "$d/"
done
"${CC:-cc}" -std=c11 -O1 -g -DPLAT_HOST -ffp-contract=off \
    -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror \
    -I"$d" app/tests/original_master_unit.c "$d/master.c" -lm -o "$d/test"
"$d/test"
