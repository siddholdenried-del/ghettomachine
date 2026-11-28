#!/bin/sh
# Build the DSP without its tree, to prove no legacy voice assets are needed.
set -eu
cd "$(dirname "$0")/../.."
d="$(mktemp -d)"
trap 'rm -rf "$d"' EXIT HUP INT TERM
mkdir -p "$d/dsp"
find app/dsp -maxdepth 1 -type f -exec cp {} "$d/dsp/" \;
python3 app/tools/gen_bongsynth_tables.py "$d/bongsynth_tables.h"
python3 app/tools/gen_bongsynth_waves.py "$d/bongsynth_waves.h"
for name in synth_unit original_voice_bank; do
    "${CC:-cc}" -std=c99 -DPLAT_HOST -O1 -g -ffp-contract=off \
      -fsanitize=address,undefined -fno-sanitize-recover=all \
      -I"$d/dsp" -I"$d" "app/tests/$name.c" "$d/dsp/synth.c" -lm -o "$d/test"
    "$d/test"
done
