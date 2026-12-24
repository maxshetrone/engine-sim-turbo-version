# Changelog

## Public Beta v0.1.7 Audio Update

- First public beta of the unified Backfire & Launch Control Sound Mod By Liamoxo.
- Includes backfires, launch RPM control, independent volumes, flames, reverb and Car Presets.
- Supports user-supplied WAV backfire and launch sounds.
- **Audio Update:** Preserves independent one-shot playback and fixes missing or muted overlapping backfires.
- **Volume consistency test fix:** Removes intensity-based random gain and the 90% per-voice peak budget. At 100% Backfire Volume, every WAV requests its original dry amplitude; the original WAVs are unchanged. High volume or overlapping pops may clip.
- Updated the CSP Lua manifest version to match this release.
- Removed the creator's personal settings and controller binding from the public package. Built-in defaults are used for new installations; existing user settings are not overwritten when folders are merged.

**Creator-tested:** CSP `0.3.0-preview445` (Shaders Patch Version ID `3978`) with **Use Extended Physics** enabled. Other configurations are unverified.
