#!/usr/bin/env python3
"""Original BongSynth voice-lab saw banks and acid saturation, signed Q15."""
import math
import sys
from pathlib import Path

out = ['/* Generated from gen_wavetable_trial.py; original BongSynth audition. */',
       'static const int16_t wt_saws[9][512] = {']
for bank in range(9):
    n = max(1, min(160, 15500 // (55 << bank)))
    v = [round(-17650*sum(math.sin(2*math.pi*i*h/512)*math.cos(.5*math.pi*h/(n+1))/h
                        for h in range(1,n+1))) for i in range(512)]
    out.append('    {')
    out.extend('        '+', '.join(map(str,v[i:i+16]))+',' for i in range(0,512,16))
    out.append('    },')
out += ['};', 'static const int16_t wt_acid_sat[129] = {']
v = [round((i*512)/(1 + 0.63*(i*512/32768))) for i in range(129)]
out.extend('    '+', '.join(map(str,v[i:i+16]))+',' for i in range(0,129,16))
out.append('};')
Path(sys.argv[1]).write_text('\n'.join(out)+'\n')
