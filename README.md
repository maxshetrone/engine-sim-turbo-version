# Engine Sim Turbo Version (ES2D Turbo Version)

**Current release: v2.2.1** — the version string lives in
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
- **Sequential twin-turbo** — `sequential_turbo(...)` node: a small primary
  turbo for low rpm plus a big secondary that is kept pre-spooled and joins
  around `transition_rpm` (smooth hand-off over `transition_width` while the
  primary phases down; `pre_spool` sets how ready the secondary is).
- **Exhaust backpressure & boost creep** — `exhaust_backpressure` (restrictive
  turbine costs boost at high rpm), `boost_creep` + `creep_start_rpm` (the
  wastegate runs out of flow near the top end, boost climbs past `max_boost`).
- **Water-methanol injection** — `water_meth(...)` node: sprays above
  `start_boost`, cools the charge by `cooling` K (denser charge = more power),
  drains a `tank_capacity` tank at `spray_rate`.
- **Fuel presets** — `charge_cooling` input on `fuel(...)` plus ready presets
  `pump_gasoline_fuel()`, `race_gas_fuel()`, `e85_fuel()`, `methanol_fuel()`.
- **Turbine/compressor extras** — `external_wastegate` (screamer pipe: loud,
  sharp wastegate sound, halves creep), `surge_threshold` + `surge_strength`
  for the compressor surge/flutter behaviour.
- **Compressor map physics** — the compressor is a wheel with a flow capacity
  (inducer size × tip speed): `compressor_choke_flow` caps boost and cuts
  efficiency when the engine demands more air than the wheel can flow, and
  flow left of the surge line (`compressor_surge_flow`, raised by pressure
  ratio, widened by `ported_shroud`) makes the compressor surge and dump the
  boost (throttle snapped shut at boost with no BOV, or a turbo too big for
  the engine). A blow-off valve prevents the lift-off surge.
- **Compound turbos** — `compound_turbo(...)` node: a low-pressure and a
  high-pressure turbo in series (pressure ratios multiply), like twincharging
  with two exhaust-driven stages.
- **Intercooler heat soak** — the intercooler core heats up under sustained
  boost: `intercooler_heat_soak` (0.35 = up to 35% of its efficiency is lost
  when soaked), `intercooler_thermal_response` (soak time), and
  `intercooler_water_air` (water-air cores soak and recover ~2.5x slower).
- **Auto-shift + shift light** — sequential gearbox mode: `transmission(...)`
  inputs `auto_shift`, `upshift_rpm`, `downshift_rpm`; `[P]` toggles it live.
  The tach frame lights orange from 94% of the redline and flashes red at
  98.5% (the shift light).
- **Exhaust cutout** — `[O]` opens the cutout: the exhaust gets ~1.8x louder,
  more direct (less reverb) and flows ~1.6x more freely at the outlet.
- **Keybinds screen** — a KEYBINDS button on the dash (also `[Tab]`) opens a
  full page listing every key and what it does.
- **Live tuning (new in v1.8.0)** — `[Z]` + wheel scales the turbo /
  supercharger whine pitch (0.50x–2.00x) and `[X]` + wheel trims the boost
  target (10%–120%); both are saved. **AUDIO page** (`[Tab]`): volume,
  convolution (reverb), high-frequency gain, low/high-frequency noise and
  the simulation frequency as clickable `[-]`/`[+]` rows plus the leveler
  meter — this replaces the old audio wheel hotkeys. **ENGINE SPEC card**
  (`[Tab]`): a read-only spec sheet of the loaded engine (cylinders,
  displacement, bore x stroke, redline, induction, nitrous, gearbox, mass,
  drivetrain, …).
- **Test driver tuning (new in v1.8.0)** — `[C]`/`[V]`/`[B]`/`[N]` + wheel:
  launch rpm, shift rpm, distance (1/4 mile, 1/2 mile, 1 mile) and rolling
  start (off / 30–120 km/h). The drag strip timer also logs the 1/2 mile, the
  standing mile and 0–300 km/h (each with a personal best).
- **Blow-off valve gated on the part (new in v1.8.0)** — the blow-off
  "psshh" only plays when `blow_off_valve` > 0 on the turbocharger; a turbo
  without one gives the compressor surge flutter instead.
- **Main menu, CAREER MODE and the IN-GAME SCRIPT EDITOR (new in v2.0.0)** —
  the game starts on a menu: CREATIVE MODE (the free sandbox) or CAREER
  MODE: start with a stock Honda B18C5 and $1500, buy upgrades in the garage
  (turbocharger, supercharger, nitrous, water-meth, race fuels, twincharging,
  sequential/compound turbos, twin-scroll, VGT), earn credits from dyno and
  drag-strip events, and **code the engine yourself in the in-game editor**:
  syntax highlighting, click-to-place cursor, typing with auto-indent, and a
  GUIDE panel with ready-made snippets that insert parts at the cursor
  (toggle it off for a plain editor). Parts you have not bought yet are
  rejected with `LOCKED PART: ...` — buy the upgrade, then apply. `[APPLY &
  TEST]` compiles and loads your script; `[RESET]` restores the stock car.
  Career progress is saved in `career.txt` next to `settings.cfg`.
- **Settings are remembered** — the game saves its settings to `settings.cfg`
  next to the exe and restores them on the next start: the audio trims
  (AUDIO page), simulation frequency, auto-shift `[P]`, exhaust cutout `[O]`,
  the consequences toggle `[J]`, traction control, turbo pitch, boost trim,
  the test driver tuning, theme and layout (picked on the STYLE screen), and
  the loaded engine. If the saved engine no longer exists the game shows
  `SAVED ENGINE NOT FOUND: <path>` and loads no engine (pick another engine
  with LOAD ENGINE).
- **Launch control tuning** — `[Page Up]` / `[Page Down]` adjust the 2-step
  rpm live in the app (100 rpm steps, hold `[Shift]` for 500).
- **Electronic boost control (EBC)** — `boost_controller`, gain, response
  time and per-gear boost targets (`boost_gear_1` … `boost_gear_6`).
- **Flex clutch** — `simulate_flex`, `max_clutch_flex`, `clutch_stiffness`,
  `clutch_damping` on `transmission(...)` (spring-damper clutch disc).
- **Vehicle** — drivetrain flex spring (`simulate_flex` on `vehicle(...)`)
  and brakes (hold `.` in the app).
- **Wheelspin & traction control (new in v1.4.0)** — the tires now have a
  grip limit (`coeff_static_friction` / `coeff_dynamic_friction` x the car's
  weight reflected through the gearing): launch harder than that and the
  tires spin. `traction_control` (0..1, on `vehicle(...)`) cuts engine
  torque by dropping sparks while the tires spin — the throttle stays
  exactly where you put it (full throttle stays full, like a real car's TC).
  `[Left]` / `[Right]` adjust it live (0.50 = half, 1.00 = full traction
  control) and the value is saved.
- **Consequences pack (new in v1.4.0)** — `boost_limit` on `engine(...)`
  (overboost protection cuts spark above the limit) and `octane` on
  `fuel(...)` (knock drops sparks when the charge pressure/temperature
  outruns the fuel). `[J]` turns the whole pack off/on for tuning.
- **Themes & layouts (new in v1.4.0; customizable since v1.6.0; STYLE screen
  since v1.7.0)** — six built-in color themes (Default, Amateur, Bubble Gum,
  Minimalistic, Night Vision, Paper) plus your own theme files, and 14 dash
  layouts (Default, Engine Wall, Dyno Sheet, Half & Half, Engine Top, Right
  Column, Wide Engine, Center Stage, Left Dash, Bottom Dash, Dyno + Engine,
  Tiny Tach, Tuner, Tach Only) plus custom layout files. The **STYLE**
  screen (dash button or `[Tab]`) shows every theme and layout as a card:
  click one to apply it (`[F4]`/`[F5]` cycling was removed in v1.7.0).
- **Demo picker (new in v1.4.0)** — `[` / `]` load the previous/next demo
  engine from `assets/engines/turbo-mod-demos/`.
- **Dashboard extras (new in v1.4.0)** — EGT (exhaust gas temperature) and
  exhaust backpressure gauges on the right cluster, and an intercooler
  sprayer `[I]` that cools the intercooler heat soak back out.
- **Dyno pull graph** — engaging the dyno `[D]` brings the torque/power
  graph to the front of the oscilloscope and clears the previous pull.
- **Nitrous oxide (new in v1.5.0)** — `nitrous(...)` on `engine(...)`:
  `bottle_mass`, `flow_rate`, `cooling`. `[N6]` arms, hold `[N7]` to spray:
  the wet N2O shot adds an oxygen-rich charge (+~100 hp on the 2JZ demo)
  and cools the intake; the bottle drains, the dash shows a **NITROUS**
  gauge, `NITROUS EMPTY` when dry. Demo 12.
- **Drag strip timer + test driver (new in v1.5.0)** — pull away from rest
  and the dash times **0-60 mph**, **0-100 km/h** and the **1/4 mile** (ET +
  trap speed), writing `<engine>_accel.txt` next to the script. `[N8]` runs
  an automatic launch (stage, clutch dump, auto-shift, brake) for repeatable
  runs.
- **Dyno ghost compare (new in v1.5.0)** — `[N9]` toggles the previous
  pull's torque/power curve as a grey ghost behind the dyno graph.
- **Weight transfer (new in v1.5.0)** — `weight_transfer_bias` (static
  driven-axle weight share, default 1.0) and `center_of_mass` (CG height,
  with `wheel_base`) shift the normal load under acceleration/braking:
  `N/(mg) = bias + (h/L)·a/g`.
- **Custom themes (new in v1.6.0; listed on the STYLE screen since v1.7.0)**
  — every `.mr` file in `assets/themes/` is a selectable theme (the six
  stock ones plus your own files, compiled on demand; recompiled
  automatically when the folder changed) and the choice is saved **by
  name** in `settings.cfg` (`theme=Night Vision`). A theme file is a script
  with one `public node use_<name>_theme` calling
  `set_application_settings(color_background: ..., ...)` — copy a stock
  theme as a template. The display name comes from the file name
  (`my_theme.mr` -> "My Theme"). A broken theme file is simply skipped; if
  no theme files can be read the built-in palette table is used.
- **Per-element dash layouts (new in v1.6.0; on the STYLE screen since
  v1.7.0)** — `.layout` text files in `assets/layouts/` are listed after the
  14 presets. A layout builds on the Default preset and can move/resize or
  hide any block *or* any individual gauge: `element <id> <x> <y> <w> <h>`
  (fractions of the window, origin bottom-left), `hide <id>` / `show <id>`
  and `color <id> 0xRRGGBB` (v1.7.0: per-element accent colour — the
  element draws in that colour instead of the theme foreground; a cluster's
  accent is inherited by its gauges). Element ids — the 7 blocks
  (`engine_view`, `right_cluster`, `osc_cluster`, `perf_cluster`,
  `load_cluster`, `mixer_cluster`, `info_cluster`) and the gauges inside
  them (`tach`, `speed`, `ignition`, `throttle`, `afr`, `fuel`, `manifold`,
  `boost`, `air_scfm`, `vol_eff`, `egt`, `backpressure`, `nitrous`,
  `perf_fps`, `perf_rt_dt`, `perf_inv_speed`, `perf_latency`,
  `perf_in_buffer`, `perf_frequency`, `load_indicators`, `load_clutch`,
  `load_gear`, `load_dyno_speed`, `load_torque`, `load_power`, `mixer_vol`,
  `mixer_conv`, `mixer_hf_gain`, `mixer_lf_noise`, `mixer_hf_noise`,
  `mixer_level`). Layouts are saved by name (`layout=Race Dash`). Two
  examples ship with the game: `race_dash.layout` and `clean_dash.layout`.
  A `<name>.png` next to the `.layout` is shown as its thumbnail on the
  STYLE screen (new in v1.7.0).
- **IMPORT THEME / IMPORT LAYOUT buttons (new in v1.6.0)** — the info panel
  has a 3x2 button grid: LOAD ENGINE | KEYBINDS / STYLE | DEMOS / IMPORT
  THEME | IMPORT LAYOUT (v1.7.0: STYLE and DEMOS added). Each import button
  opens a file dialog, copies the picked `.mr` / `.layout` file into
  `assets/themes` / `assets/layouts` and applies it immediately (it shows
  up on the STYLE screen from then on).
- **ES2D Turbo Designer (new in v1.6.0, v2 in v1.7.0)** — a free offline
  single-page web editor for both file types: drag/resize/hide the dash
  elements on a 1920x1080 schematic canvas (clusters carry their gauges),
  multi-select, undo/redo, snap guides, per-element accent colours, live
  theme preview, export `.layout` + preview `.png` + theme `.mr`, import
  `.layout`: https://maxshetrone.github.io/es2d-turbo-designer/ — source:
  https://github.com/maxshetrone/es2d-turbo-designer.
- **STYLE screen (new in v1.7.0)** — all themes and layouts on one page of
  clickable cards: themes show their palette swatches, layouts show a
  preview (a PNG if one is supplied, otherwise a cluster schematic); the
  active ones are marked ACTIVE. Click a card to apply it (it returns to
  the dash automatically), click outside (or `[Tab]`) to go back. Replaces
  the old `[F4]` / `[F5]` keys.
- **DEMOS screen (new in v1.7.0)** — a demo engine browser: every engine in
  `assets/engines/turbo-mod-demos/` with its script name; click a row to
  load it (the DEMOS button on the dash, or `[Tab]`).
- **Personal-best ghost + braking test (new in v1.7.0)** — the drag strip
  timer remembers your best 0-60 mph, 1/4 mile and 60-0 mph braking per
  engine (`<engine>_pb.txt`), shows `(PB x, +y)` / `NEW PB` deltas at each
  mark, and times a **60-0 mph braking test** (distance + time) whenever the
  car slows from above 60 mph to a stop (the test driver `[N8]` triggers it
  after every run). The accel report includes the PBs and a BRAKING TEST
  block.
- **Drivetrain layouts (new in v1.7.0)** — `drivetrain_layout` on
  `vehicle(...)`: `0` = RWD (default), `1` = FWD, `2` = AWD. FWD unloads the
  front axle under acceleration (`weight_transfer_bias` 0 = auto -> 0.62),
  AWD drives every wheel so the whole weight grips (no wheelspin). Demos
  13 (AWD launch) and 14 (FWD wheelspin) show it off.
- **Video recording (new in v1.4.2, audio + colors in v1.4.3)** —
  `[Insert]` starts/stops a video of the game:
  `<game folder>\workspace\video_capture\engine_sim_video_capture_<date>_<time>.mp4`
  — H.264 1080p **with the game's audio (AAC, mono 44.1 kHz)**, real-time
  paced, colors matching the screen (BT.709). The folder is created
  automatically and the file name is logged on the dash. Works fullscreen
  and windowed (windowed needs an even window *width*). Uses FFmpeg (GPL
  build, see `FFMPEG-LICENSE.txt` in the release zip).
- **Engine thermal model** — `heat_transfer_coefficient`, `block_temperature`
  on `engine(...)` and the `celcius(...)` script helper.
- **Exhaust audio depth** — `convolution` amount on `engine(...)`, exhaust
  `backflow_atmospheric_mixing`, pops & burbles sample layer, 2-step loop
  sound.
- **Discord Rich Presence** — shows the loaded engine, updates on reload.
- **Turbo visuals & BOOST gauge** — the turbocharger drawing has a small
  white hub the blades spin on (`position_x` / `position_y` / `visual_scale`
  place and size the graphic) and the right gauge cluster gained a **BOOST**
  (psi) gauge.
- **Dyno run export** — do a dyno pull (`[A]` turns ignition on, hold `[S]`
  for the starter, then `[D]` engages the dynometer) and when the sweep
  reaches the redline a report is written next to the engine script as
  `<engine>_dyno.txt`: peak torque, peak power, peak boost, max rpm and a
  table of the sweep every 500 rpm.
- **Demo engines** — `assets/engines/turbo-mod-demos/` (01–14) plus showcase
  engines (Rally Flat-4 Turbo, Kawasaki Ninja H2R). Demo 10 shows the
  sequential twin-turbo + water-meth + E85 setup, demo 11 the compound
  two-stage turbo setup, demo 12 the nitrous 2JZ, demo 13 an AWD launch
  car and demo 14 a FWD wheelspin car (drivetrain layouts).
- **Script reference** — [`SCRIPT_REFERENCE.md`](SCRIPT_REFERENCE.md) documents
  every script node / input of this version: default, what it is and what it
  does to the engine.
- **Feature list** — [`FEATURES.md`](FEATURES.md) lists every feature this
  fork adds over the original 0.1.12a, grouped by area, with the version each
  feature landed in (base-game features are not listed).

## Repository layout

| Path | What it is |
|---|---|
| `src/`, `include/` | The simulator C++ source code (0.1.12a base + the changes above) |
| `scripting/`, `es/` | The engine scripting language runtime and the `.mr` library definitions |
| `assets/engines/turbo-mod-demos/` | Demo engines for the new features |
| `assets/engines/boxer/`, `assets/engines/kawasaki/` | Showcase engines (Rally Flat-4 Turbo, Kawasaki Ninja H2R) |
| `SCRIPT_REFERENCE.md` | Every script value of this version, with descriptions |
| `CHANGELOG.md` | Release notes for every version |
| `FEATURES.md` | Every feature this fork adds, grouped by area with version tags |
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

The game writes its settings to `settings.cfg` in the working directory
(`bin/settings.cfg`): volume and the other mixer trims, the simulation
frequency, the auto-shift / exhaust cutout toggles and the engine you loaded
last. Replacing the exe keeps the file, so your settings survive new builds.
Delete the file to reset everything to the script defaults.

## Making a release zip

`tools/make-release.ps1` assembles the zip for a release:

- `bin/` — `engine-sim-app.exe`, its runtime DLLs and a `delta.conf` that
  points the exe at the `delta/` folder (shaders + fonts) next to it;
- `delta/` — the delta engine shader and font files from
  `dependencies/submodules/delta-studio/engines/basic/`;
- `assets/` — engines, themes (`assets/themes/*.mr`), dash layouts (`assets/layouts/*.layout`), sound library (minus `backfire-sounds/unused/`);
- `es/` — the `.mr` scripting definitions;
- `README.md`, `LICENSE`, `CHANGELOG.md`, `SCRIPT_REFERENCE.md` and `FEATURES.md` at the root.

Source code, `build/` and `dependencies/` are left out, which keeps the zip
around 55 MB instead of ~170 MB. **The `delta/` folder and `bin/delta.conf`
are required** — without them the exe cannot find its shaders and crashes on
startup.

The zip is named after `s_buildVersion` in `src/engine_sim_application.cpp`
(`ES2D-Turbo-v1.5.0.zip`), so for the next release bump that string, rebuild,
and re-run the script (`-Version vX.Y.Z` overrides the name without touching
the source). When a new zip is built, older `ES2D-Turbo-*.zip` files in
`release/` are moved into `release/old_versions/` automatically, so
`release/` always holds just the latest zip. Release history is in
[`CHANGELOG.md`](CHANGELOG.md).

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
