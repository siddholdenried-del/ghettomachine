# Original BongSynth voice candidate

This candidate replaces the **whole sound-generating voice**, not the MIDI/audio
platform or GhettoMachine's sequencer. There is no Classic switch, per-patch
fallback, or Felucca-Engines DSP or table generator in the build. The old build
is stored separately as the rollback. The fm1-base and Felucca BSP credits
remain; they cover hardware, not the sound core. Other kit, effect, platform
and preset provenance is a separate review, not changed by this claim.

All patches route through `app/dsp/bongsynth_voice.h`: pitch-band saw banks,
displaced saws for pulse, sine, triangle, hard sync, a sine sub and local noise;
then phase modulation, ring, drive, fold/clip/rectify/crush, and a multimode
state-variable filter. Generator scripts derive all the core's tables from
equations. No new project field, voice pool, or changes to the 64 controls,
modulation routes, envelope clock, mixer or preset IDs.

The new core is intentionally not sample-identical to Classic. Check that
the existing preset library still sounds useful; the availability of all
controls and a successful render do not establish tonal compatibility.
On the Mac, use `sh app/tests/original_voice.sh` for the independent DSP build
and sanitizer assertions. Only a whole-block device trial establishes the
latency and shed voice counts. The browser and plug-in are separate release gates.

## FM-1 optimization

Common low-pass control blocks can use specialized saw/sub, displaced-pulse
or sine phase-modulation loops. They are specializations of the same
oscillators and filter, not a second engine or a preset-based fallback.
The FM-1 executes the voice renderer from its bounded fast code section.
`original_voice.sh` compares the specialized code to the general math
sample for sample for the factory bank, in addition to the sanitizer tests.
