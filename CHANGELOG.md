# Changelog

All notable changes to the **ES2D Turbo Version** of Engine Simulator are
listed here, newest first. The fork is based on Engine Simulator v0.1.12a by
AngeTheGreat (MIT) — see [README.md](README.md) for credits and disclaimers.

The full script reference for the current version is in
[SCRIPT_REFERENCE.md](SCRIPT_REFERENCE.md).

## v2.2.2 — 2026-12-30 — SETTINGS screen removed

### Removed
- **The main-menu SETTINGS screen is gone again** — the 4th main-menu button
  and the audio panel's settings mode (its FULLSCREEN toggle and main-menu
  return path) are removed. Everything else from v2.2.1 stays: the editor
  Ctrl shortcuts, the audio sliders + 1 % steps, the rewritten ENGINE
  BUILDER HIGHER / LOWER texts and the per-monitor DPI awareness.

## v2.2.1 — 2026-12-30 — Ctrl shortcuts fixed, SETTINGS menu, audio sliders, DPI awareness

### Fixed
- **The editor's Ctrl shortcuts actually fire now** — the keyboard state comes
  from Raw Input, which reports Ctrl as the generic `VK_CONTROL` →
  `ysKey::Code::Control`; the editor only checked `LeftControl` /
  `RightControl` (never set), so Ctrl+Z / Ctrl+Y / Ctrl+F / Ctrl+D and the
  older Ctrl+A / C / X / V did nothing. All three codes are checked now.
- **Esc with the find bar open** closes the find bar instead of leaving the
  editor (the app's Esc handler used to jump straight to the main menu).
- **Find / undo state resets on load** — opening a script clears the undo
  history and closes the find bar (undo could step back into the previous
  file).
- **Career missions ignore a rolling start** — `[N]` + wheel rolling starts
  made the driver run a rolling launch (PBs are not counted for rolling
  runs, so the mission could never pass). Missions now temporarily force a
  standing start and restore the setting afterwards.
- **Widescreen / sharp text on scaled monitors** — the app declared only
  system DPI awareness, so a monitor running at 125–150 % Windows scaling
  got the window bitmap-stretched (stretched / blurry UI). `main()` now
  requests per-monitor DPI awareness v2 (falls back to system aware on
  older Windows).

### Added
- **SETTINGS in the main menu** — a 4th main-menu button opens the settings
  screen: the same audio mixer rows (volume, convolution, high-frequency
  gain, low/high-frequency noise, simulation frequency) plus a **FULLSCREEN**
  toggle. Click outside the rows to return to the main menu.
- **Audio bars are sliders** — click or drag a bar to set any value; the
  [-] / [+] boxes now step by 1 % (volume, low/high-frequency noise),
  0.01 (convolution), 1.0 on the display scale (high-frequency gain) and
  1.15× (simulation frequency).
- **ENGINE BUILDER side panel** — rewritten HIGHER / LOWER texts: each one
  now says what the change does to the engine (e.g. bore: "more torque and
  power across the rev range, the mid-range grows the most").

## v2.2.0 — 2026-12-30 — career rework (missions run by the test driver), garage, editor QoL

### Added
- **Missions run by the TEST DRIVER** — every event row in the career hub
  now has a `RUN` button. Clicking it switches to the dash and hands the
  mission to the test driver: dyno missions (`FIRST BOOST`, `SERIOUS POWER`,
  `FIVE HUNDRED`) get an **automatic dyno pull** (new test-driver states 5/7:
  crank the engine, engage the dynamometer, full throttle until the sweep
  reaches the redline), the acceleration missions run the 1/4 mile (0-60,
  quarter mile, braking) or the standing mile (mile, 0-300). The result
  completes the event; a run of an already-completed event pays a **repeat
  bounty** (reward / 5, min $50, `MISSION REPEAT: ... +$xxx`).
- **The garage — a second car** — `HONDA B20 [STROKER, I4]` for **$12,000**.
  Click it in the GARAGE list to buy it and switch to it; click an owned car
  to drive it. Each car has its own stock script
  (`assets/career/career_car2_stock.mr`), its own script copy
  (`career_car2.mr`), its own tune values (`tune.c2.<id>` in `career.txt`)
  and its own ENGINE BUILDER defaults. `career.txt` gains `car=` / `cars=`.
- **Editor QoL** — `Ctrl+Z` undo / `Ctrl+Y` (or `Ctrl+Shift+Z`) redo (runs
  of typed characters are one undo step, 200 steps), `Ctrl+F` find bar
  (type to search, `Enter` = next match, `Esc` = close, case-insensitive,
  wraps, selects the match), `Ctrl+D` duplicate the current line,
  auto-close for `(`, `[`, `{`, `"` (the caret lands between the pair; typing
  the closing character in front of the same character steps over it).
- **Dash quick buttons** — the info cluster button grid is now 4x2 and adds
  **AUDIO**, **ENGINE SPEC** and (in career) **CAREER HUB** (career swaps
  LOAD ENGINE for CAREER HUB and hides DEMOS).
- **MAIN MENU button on every screen** — dash (0), engine view (1), engine +
  tach (2), KEYBINDS, STYLE, DEMOS, AUDIO and ENGINE SPEC. On the engine+tach
  screen the button now sits at the top-right of the engine view (left 2/3),
  so it no longer covers the tachometer / firing-order gauges.

### Changed
- **[Tab] is now just dash <-> engine view** — the cycle no longer walks
  through KEYBINDS / STYLE / DEMOS / AUDIO / SPEC / career hub / builder.
  Those pages are opened from the dash buttons (and the MAIN MENU button).
- **Career event check** — `careerEventQualified()` (one predicate per event)
  drives both the first-time completion (full reward, as before) and the
  repeat bounty.
- **Editor font is bigger** — code 16 -> 18 px, line height 20 -> 22 px, and
  the guide body 11 -> 13 px / headings 12.5 -> 15 px (17 px lines).

## v2.1.1 — 2026-12-30 — coding tutorial, guide sections, drag scroll

### Added
- **A real Piranha coding tutorial** in the script editor's guide
  (`assets/script_editor_guide.md`, now 13 sections): the language basics
  (nodes, inputs, outputs, alias, label, functions, units, evaluation),
  a walkthrough of the stock Honda script, **how to add a turbo step by
  step**, copy-paste blocks for supercharger / twincharged / sequential /
  compound / nitrous / water-meth, the full value reference (what it is,
  higher / lower), common compile errors and how to fix them, and the editor
  controls.
- **Guide sections** — the guide header is now `[<] SECTION NAME [>]`: the
  arrows jump to the previous / next `#` section and the name in the middle
  always shows where you are.
- **Drag to scroll the guide** — click and drag inside the guide: the
  content follows the pointer, fast (one line per 4 px, about 4x the wheel).

## v2.1.0 — 2026-12-30 — ENGINE BUILDER, script editor on the main menu, scrollable guide

### Added
- **ENGINE BUILDER (career mode)** — tune the car with values instead of code.
  The career hub's TUNE ENGINE button (or `[Tab]`) opens a list of values:
  BORE, STROKE, ROD LENGTH, COMPRESSION HEIGHT, CHAMBER VOLUME (compression),
  REDLINE, REV LIMIT, TURBULENCE, BURN EFFICIENCY, INTAKE FLOW, RUNNER LENGTH,
  PLENUM VOLUME, HEADER PRIMARY, EXHAUST FLOW, EXHAUST VOLUME, CAR MASS,
  FINAL DRIVE and the BOOST values (TURBO SYSTEM, TURBO BOOST, TURBO SPOOL
  START / FULL, SUPERCHARGER BOOST, NITROUS, WATER-METH). Each row has
  `[-]` / `[+]` buttons; the right panel says **what the value is** and **what
  higher / lower values do**. Boost values stay LOCKED until the matching
  upgrade is bought. `[APPLY & TEST]` rebuilds the car from the stock script
  plus your values, compiles and loads it; `[RESET ALL]` puts everything back
  to stock. Values are saved in `career.txt` (`tune.<id>=<value>`).
- **SCRIPT EDITOR on the main menu** — a third main-menu button opens the free
  script sandbox (no upgrade checks). It edits its own copy
  (`assets/sandbox/editor_car.mr`), so career tuning and sandbox experiments
  cannot break each other. `[Esc]` / BACK return to the main menu.
- **In-depth GUIDE** — the script editor's guide panel is now a scrollable
  document loaded from `assets/script_editor_guide.md`: what every value is,
  what higher / lower values do, how a script is built, and the editor
  controls. Mouse wheel over the guide scrolls it; over the code scrolls the
  code. (The old snippet buttons are gone - the sandbox has everything
  unlocked anyway.)
- **Autocomplete preview** — while typing, the rest of the best Tab match is
  shown dimmed after the caret; pressing Tab fills it in and the status line
  shows `TAB: <name> (1/3)` - Tab again cycles the matches.
- **MAIN MENU button on the engine viewer** — screens 1 and 2 (engine view /
  engine + tach) have a MAIN MENU button in the top-right corner.

### Changed
- **Script editor font** — the editor screen (and only that screen) draws in
  its own copy of the Silkscreen face (loaded through stb_truetype with a
  zeroed atlas, see `LoadEditorFont`) laid out with the real per-glyph
  advances, which makes the code compact and readable; every other screen
  keeps the default console font untouched.
- **Thin caret** — the editor's cursor is now a thin vertical line instead of
  a block.
- The career hub's EDIT SCRIPT / RESET SCRIPT buttons are now TUNE ENGINE /
  RESET ENGINE.

## v2.0.1 — 2026-12-29 — script editor: tighter text, selection, Tab completion, scroll fix

### Fixed
- **Scrolling** — the view no longer snaps back to the cursor. The code view
  now follows the cursor only when the cursor actually moves, so the mouse
  wheel (and PageUp/PageDown) scroll anywhere in the file (before, the top
  line stuck at `cursor line - visible lines`, about line 102).

### Changed
- **Tighter letters** — the code area draws one character at a time at a
  squeezed advance (80 % of the font's advance), so the letters sit closer
  together instead of spread out. Cursor and click positions use the same
  width.

### Added
- **Text selection** — drag with the mouse, Shift+click, Shift+arrows /
  Home / End / PageUp / PageDown, or Ctrl+A to select (highlighted).
  Typing or Backspace/Delete replaces / deletes the selection.
  Ctrl+C copies, Ctrl+X cuts, Ctrl+V pastes (Windows clipboard).
- **Tab completion** — Tab completes the word before the cursor from the
  words in your script plus the engine vocabulary (turbocharger, max_boost,
  spool_start_rpm, units.bar, ...). Tab again cycles through the matches;
  with no match Tab inserts 4 spaces like before. The guide footer now lists
  the new controls.

## v2.0.0 — 2026-12-29 — MAIN MENU, CAREER MODE & THE IN-GAME SCRIPT EDITOR

### Added
- **Main menu** — the game opens on a start screen: **CREATIVE MODE** (the
  free sandbox, everything unlocked) or **CAREER MODE** (below). `[Esc]` quits.
- **CAREER MODE** — start with a stock Honda B18C5 (no forced induction),
  $1500 and a script you build yourself:
  - **Garage (CAREER hub, `[Tab]`)** — credits, an upgrade shop (click a
    row to buy) and 8 events that pay credits.
  - **Upgrades** — TURBOCHARGER $1200, SUPERCHARGER $1400, TWIN-SCROLL $900
    (needs turbo), VGT $1200 (needs turbo), NITROUS $1000, WATER-METH $800,
    RACE FUELS $500 (e85 / race gas / methanol), TWINCHARGING $2500 (needs
    turbo + supercharger), SEQUENTIAL TURBOS $2000, COMPOUND TURBOS $2000.
  - **Events** — FIRST BOOST (dyno 200 hp+, $800), QUICK LAUNCH (0-60 mph
    in 6.0 s, $1000), QUARTER MASTER (1/4 mile in 13.0 s, $1200), STOPPING
    POWER (60-0 mph in 40 m, $600), SERIOUS POWER (350 hp+, $1500), MILE
    RUNNER (standing mile in 40.0 s, $1000), 300 CLUB (0-300 km/h in 30 s,
    $2000), FIVE HUNDRED (500 hp+, $3000). They complete automatically from
    your dyno pulls, drag strip times and braking tests.
  - **Save file** — `career.txt` next to `settings.cfg` (credits, upgrades,
    events, guide toggle). Delete it to restart the career.
  - The DEMOS browser is disabled in career mode: your car is the career
    script (working copy: `assets/career/career_car.mr`).
- **IN-GAME SCRIPT EDITOR** (career screen, `[Tab]` or EDIT SCRIPT) — edit
  the engine script inside the game:
  - **Syntax highlighting** — keywords, numbers, strings and comments in
    different colours, line numbers, a cursor you can click to place, and
    keyboard editing (type, Enter with auto-indent, Tab = 4 spaces,
    Backspace/Delete, arrows, Home/End, PageUp/PageDown, wheel scroll,
    hold to repeat).
  - **Locked parts** — `[APPLY & TEST]` validates first: a part you have not
    bought yet (`turbocharger(`, `supercharger(`, `twincharged(`,
    `sequential_turbo(`, `compound_turbo(`, `nitrous(`, `water_meth(`,
    `e85_fuel(` / `race_gas_fuel(` / `methanol_fuel(`, `twin_scroll:`,
    `variable_geometry:`) is rejected with
    `LOCKED PART: <NAME> - BUY IT IN THE CAREER GARAGE`. Commented-out
    parts do not count.
  - **APPLY & TEST** saves the script, compiles it and loads the engine; a
    compile error restores the previous script and reports `COMPILE FAILED`.
    `[RESET]` restores the stock script.
  - **GUIDE panel** (GUIDE: ON/OFF, saved) — the hard parts done for you:
    9 ready-made snippets (TURBOCHARGER, SUPERCHARGER, TWIN-SCROLL, VGT,
    TWINCHARGED, SEQUENTIAL, COMPOUND, NITROUS, WATER-METH) that insert at
    the cursor with one click. Locked ones show LOCKED and refuse. Turn the
    guide off for a plain, full-width editor.

### Changed
- `[Tab]` in career mode cycles the normal screens plus the CAREER hub and
  the SCRIPT EDITOR (no DEMOS screen). In the editor `[Esc]` goes back to
  the hub instead of quitting; game hotkeys (Q/W/E/R, 1-5 slow-mo, Return,
  F, Insert, Tab) are suspended while typing.
- The game now always starts on the main menu.

## v1.8.0 — 2026-12-29 — live tuning, audio page, engine spec card, demo overhaul

### Added
- **Live turbo pitch `[Z]` + wheel** — scales the turbo / supercharger whine
  (whistle + blade-pass tone) from 0.50x to 2.00x live (Space = fine 0.01
  steps); saved as `turbo_pitch=` in `settings.cfg`.
- **Live boost trim `[X]` + wheel** — scales every turbo's `max_boost` from
  10% to 120% live (5% steps, Space = 1%); the log shows the new target in
  bar and the BOOST gauge follows the trimmed boost; saved as `boost_trim=`.
- **AUDIO mixer page** (screen 6, `[Tab]`) — volume, convolution (reverb),
  high-frequency gain, low-frequency noise, high-frequency noise and the
  simulation frequency as clickable `[-]` / `[+]` rows (click either half of
  a bar to step it), plus the read-only leveler meter. **Replaces the old
  `[Z]`/`[X]`/`[C]`/`[V]`/`[B]`/`[N]` + wheel hotkeys** — those keys are now
  free for the new features above.
- **ENGINE SPEC card** (screen 7, `[Tab]`) — read-only page of the loaded
  engine: script, cylinders, displacement, bore x stroke, redline, induction
  (every enabled turbo / blower with its boost target), nitrous, water-meth,
  overboost limit, gearbox, vehicle mass, drivetrain, traction control,
  block temperature, simulation frequency and the live turbo pitch / boost
  trim.
- **Test driver tuning** — `[C]` + wheel launch rpm, `[V]` + wheel shift rpm,
  `[B]` + wheel target distance (1/4 mile / 1/2 mile / 1 mile), `[N]` + wheel
  rolling start (off / 30 / 60 / 90 / 120 km/h); all saved in `settings.cfg`
  (`driver_launch_rpm`, `driver_shift_rpm`, `driver_distance`,
  `driver_rolling_kmh`). A rolling start creeps to speed, then floors it and
  restarts the drag timer; rolling runs are logged but do not count for PBs.
- **Standing mile, 1/2 mile and 0-300 km/h** — the drag strip timer now also
  logs 0-300 km/h, the 1/2 mile and the standing mile (ET + trap speed) with
  their own personal bests (`<engine>_pb.txt`: `zero_to_300`, `half_time`,
  `half_trap_kmh`, `mile_time`, `mile_trap_kmh`); the accel report lists them.
- **Demos 15 & 16 (showcase)** — `15_kawasaki_h2r_supercharged.mr` (the
  factory supercharged sportbike) and `16_odd_fire_v6_turbo.mr` (odd-fire V6,
  single turbo, no BOV: lift-off flutter).
- `turbo-check` accepts an optional engine script path (defaults to
  `../assets/main.mr`) and has new pitch / pitch-scale / blow-off gating
  checks.

### Changed
- **Blow-off valve gated on the part** — the blow-off "psshh" now only plays
  when a blow-off valve is fitted (`blow_off_valve` > 0 on the turbocharger);
  a turbo without one gives the compressor surge flutter instead, and a BOV
  car no longer surges. Demos 01-03, 08, 09 and 11-14 got a valve so they
  still blow off; 10 and 16 flutter.
- **Demo set rebuilt by hand: 16 demos, 16 different engines.** The old
  duplicates are gone (five 2JZ demos, five 60° V6 demos): 05 is now a
  Chevrolet 454 twin-screw, 07 an Audi 2.3 I5 twincharged, 08 a Lexus LFA V10
  (vehicle dynamics), 09 a Ferrari 412 T2 V12 (thermal & exhaust), 10 a BMW
  M52B28 sequential twin-turbo + water-meth, 11 an Audi 2.2 I5 compound
  turbo, 12 a Hayabusa turbo + nitrous, 13 the rally flat-4 AWD launch and 14
  a Honda B18C5 VTEC FWD wheelspin.

### Fixed
- **Engines with more than 8 cylinders no longer crash the simulator** — a
  fixed 8-entry scratch array in the exhaust update was written once per
  cylinder; the Merlin V12 demo died with an access violation (also hit the
  LFA V10, 412 T2 V12 and radial 9).
- **AUDIO page: simulation frequency showed `0 HZ`** — the integer frequency
  was passed to a `%.0f` format.

## v1.7.2 — 2026-12-29 — lower turbo / supercharger pitch

### Changed
- **The turbo and supercharger whine is much lower pitched.** The whistle
  swept 450–3600 Hz and now sweeps 250–1500 Hz, and the blade-pass tone
  dropped from ~4 kHz to ~1.6 kHz at full shaft speed, so the whine sits in
  the low half of the audible band instead of squealing. Only the defaults
  changed: an engine that sets `whistle_min_frequency` /
  `whistle_max_frequency` / `whistle_pitch_scale` explicitly keeps its own
  values.

## v1.7.1 — 2026-12-26 — STYLE / DEMOS click fix

### Fixed
- **Clicking a theme/layout card on the STYLE screen or a demo row on the
  DEMOS screen now applies it.** The two panels were never hooked into the
  UI hover hit-test (their mouse bounds were never set), so clicks bounced
  off them — a v1.7.0 regression that made themes, layouts and demos
  unselectable with the mouse.
- **KEYBINDS screen: click anywhere now goes back**, as the on-page hint
  says (same hit-test bug).

### Changed
- **Picking a theme or layout on the STYLE screen returns to the dash
  automatically**, just like loading a demo from the DEMOS screen does.
  `[Tab]` or clicking outside the cards still goes back without changing
  anything.

## v1.7.0 — 2026-12-25 — customization II: the STYLE screen

### Added
- **STYLE screen** — every theme (colour-swatch cards, the active one marked
  ACTIVE) and every layout (thumbnail cards, the active one marked ACTIVE)
  on one clickable page: the new **STYLE** button on the dash, or `[Tab]`.
  Clicking a card applies it immediately; clicking anywhere else (or `[Tab]`)
  goes back. **This replaces the old `[F4]` / `[F5]` cycling keys** (both are
  removed). Opening the screen re-scans the folders: themes are recompiled
  automatically when the theme folder changed (file name, size or timestamp
  - hot reload), layouts/demos are re-read every time.
- **Layout PNG previews** — put `<name>.png` next to
  `assets/layouts/<name>.layout` and the STYLE screen shows the image in the
  layout card instead of the cluster schematic (new textured-quad image
  renderer + `assets/shaders/image_shader.fx`).
- **DEMOS screen** — demo engine browser: every engine from
  `assets/engines/turbo-mod-demos/` with its script name and file name;
  click a row to load it (also the new **DEMOS** button on the dash, or
  `[Tab]`).
- **Per-element accent colours** — layout files accept
  `color <id> 0xRRGGBB`: the element then draws in that colour instead of
  the theme foreground (text, frames, needles, everything foreground
  coloured). A cluster's accent is handed down to its gauges unless they
  have their own.
- **Personal-best ghost** — the drag strip timer remembers your best 0-60
  mph, 1/4 mile ET / trap speed and 60-0 braking distance per engine
  (`<engine>_pb.txt` next to the script, loaded with the engine). Every run
  logs the delta to your best (`(PB 15.02, +0.17)` / `NEW PB (-0.11)`) and
  the accel report lists the PBs.
- **60-0 mph braking test** — automatically timed (distance + time) whenever
  the car slows from above 60 mph to a standstill; logged on the dash and
  appended to `<engine>_accel.txt` as a BRAKING TEST block. The test driver
  `[N8]` triggers it after each quarter-mile run.
- **Drivetrain layouts** — `drivetrain_layout` on `vehicle(...)`: 0 = RWD
  (default), 1 = FWD, 2 = AWD. RWD loads the rear axle under acceleration
  (unchanged); FWD unloads the front (static share ~0.62 by default); AWD
  drives every wheel so the whole weight grips (load factor 1, no
  wheelspin).
- **New demo engines** — `13_2jz_awd_launch.mr` (AWD launch) and
  `14_2jz_fwd_wheelspin.mr` (FWD wheelspin + braking).
- **ES2D Turbo Designer v2** — multi-select (`Shift`+click), undo/redo
  (`Ctrl+Z` / `Ctrl+Y`), smart snap guides to other elements' edges and
  centres, per-element accent colour editor, "Reset selected", and
  **Download preview .png** (renders the layout as the thumbnail for the
  STYLE screen).

### Changed
- `[F4]` / `[F5]` removed: themes and layouts are picked on the STYLE
  screen.
- The info panel's button grid is now 3x2: LOAD ENGINE | KEYBINDS /
  STYLE | DEMOS / IMPORT THEME | IMPORT LAYOUT (IMPORT THEME / IMPORT
  LAYOUT text size 11).
- `weight_transfer_bias` now defaults to 0 = auto (RWD/AWD 1.0, FWD 0.62);
  explicit values work as before.
- `[Tab]` cycles six screens: dash / engine view / engine + tach /
  keybinds / style / demos. Keybinds page updated.

## v1.6.0 — 2026-12-24 — customization

### Added
- **Custom themes from .mr files** — the theme list is now built from
  `assets/themes/*.mr`: every file is compiled on demand (through a temporary
  loader script, any `public node` works) and `[F4]` cycles everything found
  — the six stock themes plus your own files. The display name comes from
  the file name (`my_theme.mr` -> "My Theme"), the dash log shows
  `THEME n/N: <name>` and the choice is saved **by name** in `settings.cfg`
  (`theme=Night Vision`; numeric values from older versions are still read).
  A theme that fails to compile is skipped; if no theme files can be read
  the built-in palette table is used as a fallback.
- **Per-element dashboard layouts** — plain-text `assets/layouts/*.layout`
  files extend the `[F5]` layout cycle after the 14 built-in presets
  (`LAYOUT n/N: <name> (CUSTOM)`). Custom layouts build on the Default
  preset; `element <id> <x> <y> <w> <h>` moves/resizes any block or single
  gauge (fractions of the window, origin bottom-left) and `hide <id>` /
  `show <id>` hides it. 38 element ids cover the 7 blocks plus every gauge
  and readout inside the right cluster (tach, speed, ignition, throttle,
  afr, fuel, manifold, boost, air_scfm, vol_eff, egt, backpressure,
  nitrous), the performance cluster (perf_fps, perf_rt_dt, perf_inv_speed,
  perf_latency, perf_in_buffer, perf_frequency), the load-sim cluster
  (load_indicators, load_clutch, load_gear, load_dyno_speed, load_torque,
  load_power) and the mixer (mixer_vol, mixer_conv, mixer_hf_gain,
  mixer_lf_noise, mixer_hf_noise, mixer_level). A moved cluster carries its
  gauges proportionally; a gauge override places it anywhere on screen (the
  shift light follows the tach). Layouts are saved by name
  (`layout=Race Dash`). Two example layouts ship with the game:
  `race_dash.layout` and `clean_dash.layout`.
- **IMPORT THEME / IMPORT LAYOUT buttons** — the info panel now has a 2x2
  button grid: LOAD ENGINE | KEYBINDS on top, IMPORT THEME | IMPORT LAYOUT
  below. Each opens a file dialog, copies the picked `.mr` / `.layout` file
  into `assets/themes` / `assets/layouts` and applies it immediately (the
  file stays in the F4 / F5 cycle from then on).
- **ES2D Turbo Designer** — companion website in its own repository:
  https://maxshetrone.github.io/es2d-turbo-designer/ (source:
  https://github.com/maxshetrone/es2d-turbo-designer). Offline single-page
  editor: drag/resize/hide dash elements on a 1920x1080 schematic canvas,
  live preview of the 11 theme colours with the six stock palettes as
  presets, export `.layout`, export a theme `.mr`, import `.layout`.

### Changed
- `settings.cfg` is now read from / written to the executable's folder
  instead of the process working directory (the file dialogs can change the
  working directory, which could send the settings file elsewhere).
- LOAD ENGINE and KEYBINDS button text size reduced from 14 to 12 to fit
  the 2x2 button grid.

## v1.5.0 — 2026-12-24 — the street pack

### Added
- **Nitrous oxide system** — new `nitrous(...)` script node on `engine(...)`:
  `bottle_mass` (4.5 kg), `flow_rate` (0.045 kg/s ≈ a 100 shot) and
  `cooling` (30 K). `[N6]` arms the bottle, holding `[N7]` sprays: the N2O
  (50% O2 / 50% N2) goes into the intake as an oxygen-rich stoichiometric
  charge (more fuel burns = more power; +147 Nm ≈ +100 hp at 5000 rpm on the
  2JZ demo) and cools the charge. The bottle drains while firing; the dash
  shows a **NITROUS** gauge (bottle %) and logs `NITROUS EMPTY` when dry.
  New demo `12_2jz_nitrous.mr` (2JZ twin-scroll + nitrous).
- **Drag strip timer** — starts when the car pulls away from rest: records
  **0-60 mph**, **0-100 km/h** and the **1/4 mile** (ET + trap speed), flashes
  each mark on the dash and appends a report to `<engine>_accel.txt` next to
  the engine script when the run ends.
- **Test driver `[N8]`** — automatic acceleration run: turns the ignition on,
  cranks if needed, stages in 1st at 55% of the redline, dumps the clutch,
  shifts via auto-shift, brakes to a stop at the 1/4 mile and logs
  `TEST DRIVER: RUN COMPLETE`. Restores the previous auto-shift setting.
- **Dyno ghost compare `[N9]`** — starting a new pull keeps the previous
  pull's torque/power curves as a grey ghost behind the dyno graph (toggle
  on/off, cleared on engine load) to see what a tune change did.
- **Weight transfer physics** — the tire grip limit now includes longitudinal
  weight transfer: `weight_transfer_bias` is the static share of the weight
  on the driven axle (default 1.0 = unchanged behaviour) and
  `center_of_mass` the CG height (with `wheel_base`):
  `N/(mg) = weight_transfer_bias + (center_of_mass / wheel_base) · a/g` —
  accelerating loads the driven axle, braking unloads it.

### Changed
- Keybinds screen lists `[N6]`–`[N9]`; `*_dyno.txt` / `*_accel.txt` reports
  are gitignored.

## v1.4.3 — 2026-12-24

### Added
- **Recorded videos now have audio** — `[Insert]` recordings include the
  game's own sound as an AAC track (mono, 44.1 kHz, 192 kb/s), delayed by the
  audio buffer's latency lead (~0.1 s) so the sound lines up with the
  picture. The direct-to-video encoder grew an optional audio stream (sample
  queue -> AAC encoder -> interleaved muxing with the video).
- **Windowed recording works** — an odd window height (a maximized 1920x1080
  window has a 1904x1041 client) gets one black padding row instead of
  blocking the recording; the "CANNOT RECORD" hint now only appears for an
  odd window width or a size that is still changing. Fullscreen keeps
  working as before.

### Fixed
- **Recorded colors match the screen** — the frames' RGB->YUV conversion
  now uses the BT.709 matrix with full-range RGB in / limited-range YUV out
  (ffmpeg's swscale default is BT.601, which shifted hues slightly on 1080p)
  and the H.264 stream is tagged bt709 / limited range. Verified against an
  OS screenshot: the recorded theme background reads 14,16,18, exactly the
  on-screen value.

## v1.4.2 — 2026-12-24

### Added
- **Video recording actually works now (`[Insert]`)** — the build now ships
  the stock direct-to-video/FFmpeg recorder (CMake `DTV=ON`, FFmpeg 8.1
  shared GPL build in `dependencies\libraries\ffmpeg`, its DLLs included in
  the release zip). Press `[Insert]` to start/stop recording:
  - output: `<game folder>\workspace\video_capture\engine_sim_video_capture_<date>_<time>.mp4`
    (H.264, 1920x1080, ~40 Mbps, no audio track) — the folder is created
    automatically, each recording gets its own timestamped name;
  - the dash logs `RECORDING -> <file>` on start and `VIDEO SAVED: <file>`
    (or `RECORDING FAILED (ENCODER ERROR n)`) on stop;
  - the video is paced by wall-clock frame timestamps, so it plays in real
    time whatever frame rate the game renders at (the stock encoder assumed
    a fixed 60 fps);
  - needs an even, stable window size (H.264 requirement): if the window is
    odd-sized the dash says `CANNOT RECORD: WINDOW MUST BE EVEN-SIZED &
    STABLE (USE FULLSCREEN)` — fullscreen always works.
- direct-to-video patches (`patches/direct-to-video_ffmpeg8.patch`):
  FFmpeg 5+ const-correctness, wall-clock frame pts, and dropped frames are
  no longer submitted to the frame queue when the encoder is behind.

### Changed
- `tools\setup-dependencies.ps1` also fetches FFmpeg into
  `dependencies\libraries\ffmpeg`; `tools\build.ps1` turns on `DTV=ON` when
  it is present; `tools\make-release.ps1` ships the FFmpeg DLLs and
  `FFMPEG-LICENSE.txt` (FFmpeg GPL build, https://ffmpeg.org/legal.html).

## v1.4.1 — 2026-12-24

### Changed
- **Traction control no longer touches the throttle.** It used to ease the
  throttle plate closed while the tires spun; now it cuts engine torque by
  dropping sparks instead (up to `traction_control` of them, sized by the
  slip speed), so the throttle stays exactly where you put it — full
  throttle stays full throttle, like a real car's traction control.
- `DrivelineConstraint` exposes the tire slip speed (`getSlipSpeed()`,
  rad/s) so the traction control can size its cut; the harness traction
  control check now also reports the max slip speed and the throttle during
  the launch (0.00 = WOT held).

## v1.4.0 — 2026-12-24

### Added
- **Consequences pack** (toggle with `[J]`, saved in `settings.cfg`):
  - `boost_limit` on `engine(...)` — overboost protection: above the limit
    (Pa above ambient) the ECU cuts spark until the boost falls back below
    90% of it (hysteresis). `0` = off.
  - `octane` on `fuel(...)` — knock model: knock starts when
    `(pressure ratio − 1) × (charge temp / 298.15)²` exceeds
    `0.0137 × octane`; a knocking engine drops up to 85% of its sparks
    (stutter + power loss). `0` = off; the fuel presets set 91 (pump),
    100 (race), 105 (E85) and 120 (methanol).
  - The dash logs `OVERBOOST - BOOST CUT!` / `KNOCK - SPARK CUT!` when they
    kick in. Existing scripts are unaffected (both off by default).
- **Wheelspin + traction control** — tire grip is now simulated:
  - the driveline's coupling torque is limited to `mu × m × g × f`
    (f = effective radius through the current gear); past the static grip
    (`coeff_static_friction`) the tires spin on the dynamic grip
    (`coeff_dynamic_friction`), in both rigid and flex driveline modes.
  - `traction_control` (0..1) on `vehicle(...)`: while the tires spin the
    simulator eases the throttle closed by that fraction (0.5 = half,
    1.0 = full traction control; `[Left]` / `[Right]` adjust it live, saved).
- **Themes & layouts** — `[F4]` cycles six color themes (Default, Amateur,
  Bubble Gum, Minimalistic, Night Vision, Paper — the palettes of
  `assets/themes/*.mr`); `[F5]` cycles 14 dash layouts (Default, Engine
  Wall, Dyno Sheet, Half & Half, Engine Top, Right Column, Wide Engine,
  Center Stage, Left Dash, Bottom Dash, Dyno + Engine, Tiny Tach, Tuner,
  Tach Only). Both are saved in `settings.cfg`.
- **Demo picker** — `[` / `]` load the previous / next demo engine from
  `assets/engines/turbo-mod-demos/`.
- **Dashboard extras** — **EGT** (exhaust gas temperature, °F) and
  **BACKPR.** (exhaust backpressure, psi) gauges on the right cluster below
  the firing-order display; intercooler sprayer `[I]` (cools the heat soak
  back out); engaging the dyno `[D]` brings the torque/power graph to the
  front of the oscilloscope and clears the previous pull.

### Changed
- `vehicle(...)` defaults are now initialised in C++ too (the fallback
  vehicle for scripts without a `vehicle` block is fully defined).
- The keybinds page lists the new keys.

## v1.3.2 — 2026-12-24

### Fixed
- **Auto-shift jumped straight to the highest gear**: the shift logic
  converted the engine rpm to rpm a second time, so the upshift threshold
  always looked reached. It now upshifts at 96% of the redline (or
  `upshift_rpm`) and downshifts at ~53% of that (or `downshift_rpm`) without
  over-revving the engine.

## v1.3.1 — 2026-12-24

### Added
- **Settings persistence** — the game saves its settings to `settings.cfg`
  (next to the exe) and restores them on the next start: the audio trims
  (volume `[Z]`, convolution `[X]`, high-frequency gain `[C]`, low-frequency
  noise `[V]`, high-frequency noise `[B]`), the simulation frequency `[N]`,
  the auto-shift `[P]` and exhaust cutout `[O]` toggles, and the loaded
  engine. Saved whenever a setting changes and on exit; safe to delete.
- If the engine saved in `settings.cfg` no longer exists (or no longer
  compiles), the game shows `SAVED ENGINE NOT FOUND: <path>` and loads no
  engine (the game stays usable, load another engine with LOAD ENGINE).

### Fixed
- The shift light LED was drawn over the "ENGINE SPEED" title text; it now
  sits in the blank top-left corner of the dial.
- The "no engine" state no longer crashes on startup (the empty simulator
  was created through a null engine pointer).

## v1.3.0 — 2026-12-24

### Added
- **Compressor map physics** — the compressor is treated as a wheel with a
  rated flow (inducer area × tip speed at `max_shaft_speed`): engine flow
  above `compressor_choke_flow` chokes it (boost target capped, efficiency
  drops) and flow left of the surge line (`compressor_surge_flow`, raised by
  pressure ratio, lowered by `ported_shroud`) makes it surge and dump the
  boost. A blow-off valve (`blow_off_valve` > 0) prevents the lift-off surge.
- **Compound turbos** — `compound_turbo(low_pressure: …, high_pressure: …)`
  engine input: two turbos in series, pressure and temperature ratios
  multiply (like twincharging with two exhaust-driven stages).
- **Intercooler heat soak** — `intercooler_heat_soak` (how much intercooler
  efficiency is lost when heat-soaked), `intercooler_water_air` (water-air
  cores soak and recover ~2.5× slower).
- **Auto-shift (sequential gearbox mode)** — `transmission(...)` inputs
  `auto_shift`, `upshift_rpm`, `downshift_rpm`; `[P]` toggles it live.
- **Shift light** — the tachometer frame turns orange from 94% of the redline
  and flashes red from 98.5%.
- **Exhaust cutout** — `[O]` opens it: exhaust audio ×1.8, less reverb, and
  ~1.6× more outlet flow.
- **Keybinds screen** — a KEYBINDS button on the dash (also reachable with
  `[Tab]`) opens a full page listing every key binding and what it does.
- Demo 11 — `11_compound_turbo_v6.mr` (compound two-stage turbo V6, water-air
  intercooler, external wastegate).

### Changed
- `intercooler_thermal_response` is now the intercooler heat-soak time
  constant (heat-up; cool-down is 2× slower).
- `[Tab]` now cycles four screens: dash → engine view → engine + tach →
  keybinds.
- The LOAD ENGINE button is smaller (14 px) to share its area with the
  KEYBINDS button.
- Docs: `SCRIPT_REFERENCE.md`, README and the demo README updated; added
  `CHANGELOG.md`.

## v1.2.0 — 2026-12-22

### Added
- **Sequential twin-turbo** — `sequential_turbo(...)` engine input: primary
  turbo + pre-spooled secondary that joins around `transition_rpm`
  (`transition_width`, `pre_spool`).
- **Exhaust backpressure & boost creep** — `exhaust_backpressure`,
  `boost_creep`, `creep_start_rpm` on `turbocharger(...)`.
- **External wastegate (screamer pipe)** — `external_wastegate`: loud, sharp
  wastegate sound, halves boost creep.
- **Surge tuning** — `surge_threshold`, `surge_strength`.
- **Water-methanol injection** — `water_meth(...)` engine input: charge
  cooling above `start_boost`, tank drains at `spray_rate`.
- **Fuel presets** — `charge_cooling` input on `fuel(...)` plus presets
  `pump_gasoline_fuel()`, `race_gas_fuel()`, `e85_fuel()`, `methanol_fuel()`.
- **Launch control tuning** — `[Page Up]` / `[Page Down]` adjust the 2-step
  rpm live (100 rpm steps, `[Shift]` = 500).
- `SCRIPT_REFERENCE.md` — every script value of the version documented.
- Demo 10 — `10_sequential_turbo_water_meth.mr`.

### Fixed
- `02_2jz_twin_scroll.mr` was missing `starter_speed` (could not start).

## v1.1.0 — 2026-12-22

### Added
- **Dyno run export** — a dyno pull that reaches the redline writes
  `<engine>_dyno.txt` next to the engine script: peak torque / power / boost
  / rpm and a table of the sweep every 500 rpm (`[D]` again cancels a run).

### Fixed
- 2JZ twin-scroll demo could not be started (starter speed).

## v1.0.2 — 2026-12-22

### Removed
- Exhaust pipe / stack / flame visuals (did not match the game's art style) —
  back to the clean turbo graphic.

## v1.0.1 — 2026-12-22

### Added / Changed
- Turbo exhaust visuals overhaul: all-bank exhaust pipes, volute turbine
  housing with inlet flange, thinner port-sized pipes, `exhaust_x`,
  `exhaust_y`, `exhaust_angle` placement, flames tilt with the stack; demo
  turbo placement fix.

## v1.0.0 — 2026-12-22

First public release: turbochargers, superchargers (roots / twin-screw /
centrifugal), twincharging, electronic boost control + bypass, flex clutch,
drivetrain flex, engine thermal model, exhaust convolution depth, pops and
2-step sounds, Discord rich presence, turbo visuals + crackle flames, BOOST
gauge, demo engines.

## Before v1.0.0

Initial fork development: turbo/supercharger/twincharging physics, backfire &
2-step sound sample packs, turbo exhaust visuals and the boost gauge.
