#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""BongSynth's offline coefficient tables at its internal 44.1 kHz rate."""
import math
import sys
from pathlib import Path

FS = 44100
def table(name, typ, seq):
    values = list(seq)
    return (f"static const {typ} {name}[{len(values)}] = {{\n" +
            "".join("    " + ", ".join(map(str, values[i:i+12])) + ",\n"
                    for i in range(0, len(values), 12)) + "};\n")
def f(value):
    return f"{value:.10e}f"
Path(sys.argv[1]).write_text(
    "/* Generated from equations in gen_bongsynth_tables.py. */\n" +
    table("bs_sine", "int16_t", (round(32767*math.sin(math.tau*i/512)) for i in range(512))) +
    table("bs_high_octave", "uint32_t",
          (round((2**32/FS)*440*2**(((1856+i)/16-69)/12)) for i in range(192))) +
    table("bs_cutoff", "float",
          (f(math.tan(math.pi*30*(15800/30)**(i/127)/FS)) for i in range(128))))
