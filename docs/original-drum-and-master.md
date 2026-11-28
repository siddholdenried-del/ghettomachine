# Original BongDrums mix and BongMaster candidate

- **Drum voices:** the 11 physical pads already use the original BongDrums
  renderers. The old 808/909 units now emit no code or data in an FM-1 build.
  They remain available to host comparisons; keep their credits and assets
  with the references. The common build configuration still generates the
  reference headers for the host. Compatibility names and saved IDs remain.
- **Drum bus:** pan, gain curves, strike trims and saturation use local
  math. Bus routing, controls, presets, saved data, and voice code are intact.
- **Master:** independent stereo compressor, keyed pump, DJ filter,
  limiter and output gain. The tape/EQ/stereo and meter retain their controls
  and use locally derived math. Meters, USB routing, and all stored parameter
  IDs remain valid. Named master presets may sound different because the
  old algorithms are no longer in this candidate.
- **Limiter:** stereo-linked lookahead is 64 samples (about 1.45 ms) only when
  the safety limiter is on. The existing global chain bypass deliberately keeps
  safety limiting enabled if LIMIT is on, with unity input gain. Disabling the
  limiter removes that lookahead. Dry exports/stems are not retimed.
- **Claims:** this replaces the audio processing in these engines, not the
  complete firmware. BSP, general firmware support and other modules retain
  their respective licenses and credits.

Use `sh app/tests/bong_mix_source_gate.sh` and
`sh app/tests/drum_bus_original.sh` for focused dependency and sound checks.
