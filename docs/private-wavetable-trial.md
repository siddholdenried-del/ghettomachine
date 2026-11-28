# Historical FM-1 wavetable trial

This note describes the earlier trial at `3ed5bd9`, not current firmware. The trial's Classic fallback and A/B harness were replaced by the [original BongSynth core](original-bongsynth.md).

The trial started from GhettoMachine `c23391c`. It changed only the sound path, not the song, project, pattern, file addresses, or settings schema.

- **ACID SAW** selects the new path by default. Uses the audition's offline band-limited saws, sine sub and original (x/(1+.63|x|)) saturation as a Q15 lookup. Tied slides, accents and cutoff remain firmware controls.
- **PWM STRINGS**, **PWM STAB** and other compatible PWM patches select the new path. Offset saw-edge differences give the PWM, centered on the audition's width and controllable by the existing knob and modulation.
- **FM BELL** and other incompatible features stay Classic. This is an integration audition, not a claim of sample parity to the standalone lab: the firmware still controls envelopes, filter envelope, pitch, keys, voice allocation and mixing.
- Classic is still the fallback for FM / oscillator-2 override / ring / waveshaper / extra OSC-2 pitch / non-low-pass / noise. A Classic-only instrument can be built with `GM_CLASSIC_VOICE_ONLY`; for bench use the unchanged source package instead.
- The new renderer runs from flash, behind one named RAM dispatch; no new per-voice state. Real timing for the flash renderer still needs an FM‑1 run before any public release, with ACID one voice, PWM eight voices and a drum + three synth stress pattern. Watch LATE, widest block, and audio dropouts; no SAVE during the test.
- Host DSP A/B: `sh app/tests/wavetable_trial.sh`. Matches FM Bell sample-for-sample over 20,480 frames. Ordinary target image and host simulator used the pinned JieLi source tree and identical baseline generated asset inputs. Format 9 fixture loads and saves/reboots in unchanged format 14 on the simulator.
