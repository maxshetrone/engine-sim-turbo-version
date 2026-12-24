# Engine Sim Turbo Version (ES2D Turbo Version)

**Current release: v1.0.1** — the version string lives in
`src/engine_sim_application.cpp` (`s_buildVersion`) and is shown in the
window title, the BUILD line and in Discord.

## ⚠️ Please read this first — credits & disclaimer

**This is an unofficial, non-commercial fan project. I am NOT affiliated with
AngeTheGreat (Ange Yaghi) or with Engine Simulator in any way.**

- This repository is a **modified copy of the open-source Engine Simulator
  v0.1.12a source code**
  ([ange-yaghi/engine-sim](https://github.com/ange-yaghi/engine-sim), last
  public commit `85f7c3b`). The original code is **© 2022 AngeTheGreat
  (Ange Yaghi)** and was released under the MIT license (see [`LICENSE`](LICENSE)).
  All original code and ideas belong to him.
- **Full credit for Engine Simulator goes to AngeTheGreat.** Please check out
  and support the original project:
  [YouTube](https://www.youtube.com/@AngeTheGreat) ·
  [GitHub](https://github.com/ange-yaghi/engine-sim) ·
  [Engine Simulator Community Edition](https://github.com/Engine-Simulator/engine-sim-community-edition).
- This is a **fun hobby project made with the help of AI** (an AI coding
  assistant). It is not meant to compete with, replace, or profit from the
  original in any way. **I will never sell it or present it as my own work.**
- **If AngeTheGreat (or anyone acting on his behalf) wants this repository
  taken down, I will do so as soon as possible — just reach out / open an
  issue and it's gone.**
- Everything that differs from the original 0.1.12a source is my own
  modification of that MIT-licensed code. The complete diff against the
  original source is included in
  [`patches/es2d_custom_build.patch`](patches/es2d_custom_build.patch).
- The original Engine Simulator README is kept as
  [`README-upstream.md`](README-upstream.md).

## What is this project?

"Engine Sim Turbo Version" is my custom version of the Engine Simulator
0.1.12a engine core with extra, game-style features added on top (forced
induction, clutches, drivetrain, thermal model, exhaust audio). I also
maintain a companion web app for building engines and exporting `.mr` engine
scripts ("Engine Maker Turbo Version", kept in a separate folder outside this
repository).

## Features added on top of the original 0.1.12a engine

- **Turbochargers** — `turbocharger(...)` node: spool/decay dynamics, shaft
  inertia, turbine geometry (A/R, wheel sizes) that changes spool, twin-scroll
  and variable-geometry (VGT) options, blow-off and compressor-surge audio,
  whistles, anti-lag.
- **Superchargers** — `supercharger(...)` node: belt-driven roots,
  twin-screw and centrifugal blowers (boost follows rpm / rpm², no lag),
  real drive power loss, blower whine, bypass valve.
- **Twincharging** — `twincharged(...)` node: a blower and a turbo compounded
  in series (pressure ratios multiply) with blower bypass.
- **Electronic boost control (EBC)** — `boost_controller`, gain, response
  time and per-gear boost targets (`boost_gear_1` … `boost_gear_6`).
- **Flex clutch** — `simulate_flex`, `max_clutch_flex`, `clutch_stiffness`,
  `clutch_damping` on `transmission(...)` (spring-damper clutch disc).
- **Vehicle** — drivetrain flex spring (`simulate_flex` on `vehicle(...)`)
  and brakes (hold `.` in the app). The drive model matches stock 0.1.14a:
  the driveline is always locked to the car (no tire slip).
- **Engine thermal model** — `heat_transfer_coefficient`, `block_temperature`
  on `engine(...)` and the `celcius(...)` script helper.
- **Exhaust audio depth** — `convolution` amount on `engine(...)`, exhaust
  `backflow_atmospheric_mixing`, pops & burbles sample layer, 2-step loop
  sound.
- **Discord Rich Presence** — shows the loaded engine, updates on reload.
- **Turbo visuals & BOOST gauge** — the turbocharger drawing has a volute
  turbine housing with an inlet flange, procedural exhaust pipes from
  **every** cylinder bank's head into the turbine (they follow `position_x` /
  `position_y`, get thicker with bigger exhaust ports, and can be placed by
  hand with `exhaust_x` / `exhaust_y` / `exhaust_angle`), a stack going up
  from the turbo that shoots small flames (tilted with the stack) when the
  crackle/pops layer fires, and a small white hub the blades spin on. The
  right gauge cluster gained a **BOOST** (psi) gauge.
- **Demo engines** — `assets/engines/turbo-mod-demos/` (01–09) plus showcase
  engines (Rally Flat-4 Turbo, Kawasaki Ninja H2R).

## Repository layout

| Path | What it is |
|---|---|
| `src/`, `include/` | The simulator C++ source code (0.1.12a base + the changes above) |
| `scripting/`, `es/` | The engine scripting language runtime and the `.mr` library definitions |
| `assets/engines/turbo-mod-demos/` | Demo engines for the new features |
| `assets/engines/boxer/`, `assets/engines/kawasaki/` | Showcase engines (Rally Flat-4 Turbo, Kawasaki Ninja H2R) |
| `patches/` | Diffs against the original 0.1.12a source, including the piranha build fix |
| `tools/` | Helper scripts to fetch dependencies and build |
| `README-upstream.md` | The original Engine Simulator README |

## How to build (Windows)

Requirements: Windows 10/11 x64, Visual Studio 2022 (Desktop development with
C++), CMake, Git, and the **SDL2**, **SDL2_image** and **Boost (filesystem)**
libraries (e.g. installed with scoop or vcpkg).

1. Clone this repository.
2. Fetch the dependency repositories (they belong to AngeTheGreat and are
   pinned to the same commits as the original Engine Simulator source):
   ```powershell
   powershell -ExecutionPolicy Bypass -File tools\setup-dependencies.ps1
   ```
3. Build:
   ```powershell
   powershell -ExecutionPolicy Bypass -File tools\build.ps1
   ```
   or run CMake yourself:
   ```powershell
   cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.5
   cmake --build build --config Release --target engine-sim-app turbo-check
   ```
   (`-DCMAKE_POLICY_VERSION_MINIMUM=3.5` is only needed with CMake 4.x — it
   lets the older sub-project files configure.)

   If CMake cannot find SDL2 / SDL2_image / Boost, point it at them, e.g.:
   ```powershell
   $env:SDL2DIR      = "C:/path/to/sdl2"
   $env:SDL2IMAGEDIR = "C:/path/to/sdl2_image"
   cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 `
     -DSDL2_IMAGE_INCLUDE_DIR="C:/path/to/sdl2_image/include/SDL2_image" `
     -DSDL2_IMAGE_LIBRARY="C:/path/to/sdl2_image/lib/SDL2_image.lib" `
     -DBoost_DIR="C:/path/to/boost/lib/cmake/Boost-<version>"
   ```

## Running

The game loads `../assets/main.mr` relative to its working directory, so the
executables live in the `bin` folder next to `assets`. `bin` also needs the
runtime DLLs from the official Engine Simulator 0.1.12a release
(`SDL2.dll`, `SDL2_image.dll`, `d3dcompiler_47.dll`, …).

Binaries and DLLs are not committed to this repository. To run the game:

1. Take the `bin` folder from the official Engine Simulator 0.1.12a release.
2. Copy your freshly built `engine-sim-app.exe` (and `turbo-check.exe`) over
   the ones in `bin`.
3. Run `bin/engine-sim-app.exe`.

## Making a release zip

`tools/make-release.ps1` assembles the zip for a release:

- `bin/` — `engine-sim-app.exe`, its runtime DLLs and a `delta.conf` that
  points the exe at the `delta/` folder (shaders + fonts) next to it;
- `delta/` — the delta engine shader and font files from
  `dependencies/submodules/delta-studio/engines/basic/`;
- `assets/` — engines, themes, sound library (minus `backfire-sounds/unused/`);
- `es/` — the `.mr` scripting definitions;
- `README.md` and `LICENSE` at the root.

Source code, `build/` and `dependencies/` are left out, which keeps the zip
around 55 MB instead of ~170 MB. **The `delta/` folder and `bin/delta.conf`
are required** — without them the exe cannot find its shaders and crashes on
startup.

The zip is named after `s_buildVersion` in `src/engine_sim_application.cpp`
(`ES2D-Turbo-v1.0.1.zip`), so for the next release bump that string, rebuild,
and re-run the script (`-Version vX.Y.Z` overrides the name without touching
the source).

## Sound sample packs

The pops & two-step sound layers use the `.wav` clip folders:

- `assets/sound-library/turbo/backfire-sounds/` — backfire / pops clips
- `assets/sound-library/turbo/2-step/` — 2-step / launch-control clips

**Credit:** these clip collections come from third-party sound packs — the
`backfire-sounds/` folder (including `unused/`) is the *Backfire & Launch
Control Sound Mod By Liamoxo* for Assetto Corsa, and the 2-step clips are its
generic 2-step / launch sounds. They belong to their respective authors and
are included here, with credit, so the game has sounds out of the box. **If
you are an author and would like them removed, open an issue and I will take
them down right away.** You can also drop your own WAV files into these
folders — the game randomises whatever it finds there.

## License & third-party credits

- Original Engine Simulator code: **MIT license, © 2022 AngeTheGreat
  (Ange Yaghi)** — see [`LICENSE`](LICENSE).
- My modifications: same MIT license. See
  `patches/es2d_custom_build.patch` for the full list of changes.
- Dependencies (fetched by `tools/setup-dependencies.ps1`, not included):
  delta-studio, simple-2d-constraint-solver, piranha, csv-io,
  direct-to-video — all by AngeTheGreat, with their own licenses.
- Sound sample packs: backfire & 2-step clips belong to their respective
  authors (see "Sound sample packs" above; included with credit — removal on
  request).

## Takedown

If AngeTheGreat (or anyone acting on his behalf) would like this repository
removed, open an issue here or contact me — I will take it down as soon as
possible. Full credit for Engine Simulator goes to AngeTheGreat.
