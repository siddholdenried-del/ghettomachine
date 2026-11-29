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
for name in synth_unit original_voice_bank mono_priority preset_frontier_test; do
    "${CC:-cc}" -std=c99 -DPLAT_HOST -O1 -g -ffp-contract=off \
      -fsanitize=address,undefined -fno-sanitize-recover=all \
      -I"$d/dsp" -I"$d" "app/tests/$name.c" "$d/dsp/synth.c" -lm -o "$d/test"
    "$d/test"
    if [ "$name" = preset_frontier_test ]; then GM_OLD_PRESETS=1 "$d/test"; fi
done
# The fast control-block versions must produce the same sample bytes as the
# general original renderer for every factory preset. There is no Classic arm.
for mode in FAST GENERIC; do
    flags=""
    if [ "$mode" = GENERIC ]; then flags="-DBS_FORCE_GENERIC"; fi
    "${CC:-cc}" -std=c99 -DPLAT_HOST -O2 -ffp-contract=off $flags \
        -I"$d/dsp" -I"$d" app/tests/original_voice_bank.c "$d/dsp/synth.c" -lm -o "$d/check"
    "$d/check" samples > "$d/$mode"
done
cmp "$d/FAST" "$d/GENERIC"
echo 'All factory presets: specialized and general original renderers match sample for sample'
