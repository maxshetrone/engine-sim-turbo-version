# Troubleshooting

**Public Beta v0.1.7 Audio Update**

**App missing:** Confirm both `apps/python` and `apps/lua` mod folders are present. Enable the Python app in Content Manager and restart the game.

**Waiting for CSP companion:** Confirm CSP is enabled, the Lua app contains `manifest.ini`, and older standalone versions are disabled.

**Launch control not working:** Enable **Use Extended Physics**, turn Launch Control ON, assign your own button and choose an RPM. Launch audio requires roughly 95% throttle near the target RPM.

**No backfires:** Turn Backfire ON, check RPM thresholds and activity, then try **Test Backfire Audio** or **Reload Backfire WAVs**.

**Flames missing:** Check the separate Backfire and Launch flame switches, brightness and your vehicle's exhaust outlets.

**Preset not loading:** Confirm the active Car ID in Global Settings and use **SAVE CAR PRESET**. Presets are stored under the Python app's `Car Presets` folder.

**Short pops seem incomplete:** Confirm the updated `bf_companion.lua` is installed. Each backfire uses its own audio event. Try a moderate volume to rule out clipping.

**Backfires sound distorted:** At 100% the WAV's original dry amplitude is preserved. Higher volume settings and overlapping samples may clip. Lower Backfire Volume if you hear distortion.

**Tested CSP:** `0.3.0-preview445`, Version ID `3978`. Other setups are not guaranteed.
