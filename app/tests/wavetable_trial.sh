#!/bin/sh
# Run from repository root after the normal host build generated fe_tables.h.
set -eu
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
for flavor in trial classic; do
    defs="-DPLAT_HOST"
    [ "$flavor" = trial ] || defs="$defs -DGM_CLASSIC_VOICE_ONLY"
    "${CC:-cc}" $defs -std=c99 -O2 -ffp-contract=off -Iapp/dsp -Iapp/build/gen \
      app/tests/wavetable_trial.c app/dsp/synth.c -o "$T/$flavor"
    "$T/$flavor" >"$T/$flavor.raw"
done
python3 - "$T" <<'PY'
from pathlib import Path
from sys import argv
t = Path(argv[1])
w, c = (t / 'trial.raw').read_bytes(), (t / 'classic.raw').read_bytes()
n = 32 * 640 * 4
assert len(w) == len(c) == n * 3
assert w[:n] != c[:n] and w[n:n*2] != c[n:n*2]
assert w[n*2:] == c[n*2:]
print("PASS: new Acid/PWM samples differ; all 20,480 FM Bell samples match Classic byte for byte")
PY
