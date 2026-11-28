#!/bin/sh
# The original master utility stage and physical firmware's reference units
# must compile without a generated 808/909 sample bank or X0X source dependencies.
set -eu
cd "$(dirname "$0")/../.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=c99 -c app/dsp/drums.c -o "$tmp/metadata.o"
for voice in drum808 drum909; do
    "${CC:-cc}" -std=c99 -c "app/dsp/$voice.c" -o "$tmp/$voice.o"
    if nm "$tmp/$voice.o" | grep -E '[[:space:]][TDBR][[:space:]]'; then
        echo "FAIL: $voice code or data is available in a non-host build" >&2
        exit 1
    fi
done
if grep -En 'fastmath|x0x_|\bfm_[a-z0-9_]+' app/dsp/mbus.c app/dsp/mbus.h; then
    echo 'FAIL: the master utility unit still depends on old maths or descriptors' >&2
    exit 1
fi
echo 'PASS: 808/909 reference units are host-only; master utility has no X0X helper imports'
