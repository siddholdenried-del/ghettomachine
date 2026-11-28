# Independent drum and master build
1. Build FM-1 reference voice units without generated legacy audio, and fail if they emit symbols. Gate master utility DSP on missing historical includes/helpers. Keep legacy host tests and credits.
2. Remove borrowed math/pan from the drum bus and track glue, retain all 11 pad renderers, velocity behavior, recipes and IDs.
3. Replace inherited master compressor, filter, pump and limiter; preserve controls, bypass and persisted IDs. Use independent local math for EQ, tape, stereo and meters without changing these stages' contract.
4. Run source gates, cover bypass, level and stereo ranges, and compare host CPU, all-pad levels, loudness and simulator tests. Any expected sonic differences must be labeled.
5. Build the exact firmware and inspect its symbols and memory gates. First a no-save four-track stress trial with both cores, sends, mastering, continuous USB and stable fallback package; only install the playable build after measurements pass. Do not push or touch browser/plug-ins as part of the FM-1 trial.
