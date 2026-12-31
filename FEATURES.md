# ES2D Turbo Version — Feature List

Everything below was **added by this fork** on top of Engine Simulator
v0.1.12a by AngeTheGreat (MIT). Base-game features (dyno, starter, ignition,
basic turbocharging, oscilloscope, audio synthesizer, …) are not listed.

Each entry carries the version it landed in (`vX.Y.Z`). For the full change
notes of a version (including fixes and internal changes) see
[CHANGELOG.md](CHANGELOG.md); for the script inputs see
[SCRIPT_REFERENCE.md](SCRIPT_REFERENCE.md).

---

## Forced induction & engine physics

- **Superchargers** (roots / twin-screw / centrifugal) and **twincharging**
  (blower + turbo in series, `twincharged(...)`) — v1.0.0.
- **Electronic boost control (EBC)** with bypass, gain, response time and
  per-gear boost targets — v1.0.0.
- **Flex clutch** (`simulate_flex`, `max_clutch_flex`, `clutch_stiffness`,
  `clutch_damping` on `transmission(...)`) and **drivetrain flex spring**
  (`simulate_flex` on `vehicle(...)`) — v1.0.0.
- **Engine thermal model** — `heat_transfer_coefficient` and
  `block_temperature` on `engine(...)`, `celcius(...)` helper — v1.0.0.
- **Exhaust convolution depth** — `convolution` amount on `engine(...)` — v1.0.0.
- **Sequential twin-turbo** — `sequential_turbo(...)`: primary turbo plus a
  pre-spooled secondary that joins around `transition_rpm`
  (`transition_width`, `pre_spool`) — v1.2.0.
- **Exhaust backpressure & boost creep** — `exhaust_backpressure`,
  `boost_creep`, `creep_start_rpm` on `turbocharger(...)` — v1.2.0.
- **External wastegate (screamer pipe)** — `external_wastegate`: loud wastegate
  sound, halves boost creep — v1.2.0.
- **Surge tuning** — `surge_threshold`, `surge_strength` — v1.2.0.
- **Water-methanol injection** — `water_meth(...)`: charge cooling above
  `start_boost`, tank drains at `spray_rate` — v1.2.0.
- **Fuel presets with charge cooling** — `charge_cooling` on `fuel(...)`,
  `pump_gasoline_fuel()`, `race_gas_fuel()`, `e85_fuel()`,
  `methanol_fuel()` — v1.2.0.
- **Compressor map physics** — choke (`compressor_choke_flow`), surge line
  (`compressor_surge_flow`, `ported_shroud`), blow-off valve
  (`blow_off_valve`) — v1.3.0.
- **Compound turbos** — `compound_turbo(low_pressure: …, high_pressure: …)` —
  v1.3.0.
- **Intercooler heat soak** — `intercooler_heat_soak`,
  `intercooler_water_air` (water-air cores soak/recover ~2.5× slower) — v1.3.0.
- **Auto-shift (sequential gearbox mode)** — `auto_shift`, `upshift_rpm`,
  `downshift_rpm` on `transmission(...)`, `[P]` toggles it live — v1.3.0.
- **Consequences pack** — `boost_limit` on `engine(...)` (overboost spark
  cut with hysteresis) and `octane` on `fuel(...)` (knock model: drops sparks
  when the charge outruns the fuel); `[J]` toggles the pack — v1.4.0.
- **Wheelspin + traction control** — tire grip limit `mu × m × g × f` with
  static/dynamic friction (`coeff_static_friction`,
  `coeff_dynamic_friction`), `traction_control` (0..1) on `vehicle(...)`;
  `[Left]` / `[Right]` adjust it live — v1.4.0; the TC cuts sparks (not the
  throttle) sized by tire slip speed — v1.4.1.
- **Nitrous oxide** — `nitrous(...)` on `engine(...)`: `bottle_mass`,
  `flow_rate`, `cooling`. `[N6]` arms the bottle, hold `[N7]` to spray
  (oxygen-rich charge + intake cooling, bottle drains, gauge + `NITROUS EMPTY`
  log) — v1.5.0.
- **Weight transfer** — `weight_transfer_bias`, `center_of_mass` (with
  `wheel_base`): `N/(mg) = bias + (h/L)·a/g` under acceleration/braking —
  v1.5.0.
- **Drivetrain layouts** — `drivetrain_layout` on `vehicle(...)`: 0 RWD
  (acceleration loads the rear), 1 FWD (acceleration unloads the front, bias
  0.62 by default), 2 AWD (every wheel drives, the whole weight grips — no
  wheelspin); `weight_transfer_bias` 0 = auto — v1.7.0.
- **Live boost trim `[X]` + wheel** — scales every turbo's `max_boost` from
  10% to 120% live (saved as `boost_trim=`; the BOOST gauge and the log
  follow the trimmed target) — v1.8.0.

## Sounds

- **Backfire / pops sample layer** and **2-step launch loop sound** — v1.0.0.
- **External wastegate scream** — v1.2.0.
- **Exhaust cutout `[O]`** — exhaust audio ×1.8, less reverb, ~1.6× more
  outlet flow — v1.3.0.
- **Lower turbo / supercharger whine** — the whistle sweeps 250–1500 Hz
  (was 450–3600) and the blade-pass tone sits at ~1.6 kHz max (was
  ~4 kHz) — v1.7.2.
- **Live turbo pitch `[Z]` + wheel** — scales the whine (whistle + blade-pass
  tone) 0.50×–2.00× live, saved in `settings.cfg` — v1.8.0.
- **Blow-off valve gated on the part** — the blow-off "psshh" only plays when
  `blow_off_valve` > 0; a turbo without one gets the compressor surge flutter
  instead (and a BOV car does not surge) — v1.8.0.
- **AUDIO mixer page** (`[Tab]`) — volume, convolution, high-frequency gain,
  low/high-frequency noise and the simulation frequency as clickable
  `[-]`/`[+]` rows plus the leveler meter; replaces the old audio wheel
  hotkeys — v1.8.0.

## Driving, drag strip & test tools

- **Demo picker** — `[` / `]` load the previous / next engine from
  `assets/engines/turbo-mod-demos/` — v1.4.0.
- **Drag strip timer** — starts when the car pulls away from rest: **0-60
  mph**, **0-100 km/h**, **1/4 mile** (ET + trap speed); appends
  `<engine>_accel.txt` next to the engine script — v1.5.0.
- **Personal-best ghost** — best 0-60, 1/4 mile ET/trap and 60-0 braking per
  engine in `<engine>_pb.txt`; live `(PB x, +y)` / `NEW PB` deltas at each
  mark; PBs listed in the accel report — v1.7.0.
- **60-0 mph braking test** — automatically timed (distance + time) when the
  car slows from above 60 mph to a stop; logged and appended to
  `<engine>_accel.txt` as a BRAKING TEST block (the test driver triggers it
  after each run) — v1.7.0.
- **Test driver `[N8]`** — automatic acceleration run: ignition on, stage in
  1st at 55% of the redline, clutch dump, auto-shift, brakes to a stop at the
  1/4 mile — v1.5.0.
- **Launch control tuning** — `[Page Up]` / `[Page Down]` adjust the 2-step
  rpm live (100 rpm steps, `[Shift]` = 500) — v1.2.0.
- **Standing mile, 1/2 mile & 0–300 km/h** — the drag strip timer also logs
  these (ET + trap speed), each with its own personal best in
  `<engine>_pb.txt` and the accel report — v1.8.0.
- **Test driver tuning** — `[C]` + wheel launch rpm, `[V]` + wheel shift rpm,
  `[B]` + wheel distance (1/4 mile, 1/2 mile, 1 mile), `[N]` + wheel rolling
  start (off / 30–120 km/h); saved in `settings.cfg`. Rolling runs restart
  the drag timer at the launch and do not count for PBs — v1.8.0.

## Dyno

- **Dyno run export** — a pull that reaches the redline writes
  `<engine>_dyno.txt` next to the engine script (peak torque / power / boost /
  rpm + a table every 500 rpm) — v1.1.0.
- **Dyno graph auto-focus** — engaging the dyno `[D]` brings the torque/power
  graph to the front of the oscilloscope and clears the previous pull — v1.4.0.
- **Dyno ghost compare `[N9]`** — the previous pull stays as a grey ghost
  behind the dyno graph — v1.5.0.

## Dash, gauges & visual feedback

- **BOOST gauge** and **turbo visuals** (hub, blade spin, `position_x` /
  `position_y` / `visual_scale`) — v1.0.0.
- **Shift light** — the tachometer frame turns orange from 94% of the redline
  and flashes red from 98.5% — v1.3.0.
- **EGT (exhaust gas temperature) and BACKPR. (backpressure) gauges** on the
  right cluster — v1.4.0.
- **Intercooler sprayer `[I]`** — cools the intercooler heat soak back out —
  v1.4.0.
- **NITROUS bottle gauge** — v1.5.0.

## Customization (themes, layouts, designer)

- **Color themes** — six built-in palettes (Default, Amateur, Bubble Gum,
  Minimalistic, Night Vision, Paper) — v1.4.0 → **custom themes from `.mr`
  files** in `assets/themes/` (compiled on demand, named from the file name,
  saved by name) — v1.6.0.
- **Dash layouts** — 14 built-in presets — v1.4.0 → **per-element `.layout`
  files** in `assets/layouts/`: `element <id> <x> <y> <w> <h>` /
  `hide <id>` for 38 element ids (7 blocks + every gauge inside them) —
  v1.6.0.
- **STYLE screen** — every theme (swatch cards) and layout (thumbnail cards)
  as a clickable page: clicking a card applies it and returns to the dash;
  replaces the `[F4]`/`[F5]` cycling keys; themes hot-reload when the folder
  changes — v1.7.0 (click fix + auto-return: v1.7.1).
- **Layout PNG previews** — `<name>.png` next to a `.layout` is shown in
  its STYLE card (textured-quad UI image renderer) — v1.7.0.
- **Per-element accent colours** — `color <id> 0xRRGGBB` in layout files
  (clusters hand their accent down to their gauges) — v1.7.0.
- **Sample layouts** — `race_dash.layout`, `clean_dash.layout` — v1.6.0.
- **IMPORT THEME / IMPORT LAYOUT buttons** on the dash — pick a file, it is
  copied into `assets/themes` / `assets/layouts` and applied immediately —
  v1.6.0.
- **ES2D Turbo Designer** — free offline web page to design layouts and
  themes visually and export `.layout` / theme `.mr` files:
  https://maxshetrone.github.io/es2d-turbo-designer — v1.6.0; **v2**
  (multi-select, undo/redo, snap guides, accent colours, preview `.png`
  export) — v1.7.0.

## App & quality of life

- **Keybinds screen** — a KEYBINDS button on the dash (also `[Tab]` cycling
  through the screens) opens a full page listing every key — v1.3.0.
- **DEMOS screen** — demo engine browser: every engine in
  `assets/engines/turbo-mod-demos/` with its script name, click to load
  (DEMOS button on the dash or `[Tab]`) — v1.7.0.
- **ENGINE SPEC card** — read-only page (`[Tab]`) of the loaded engine:
  cylinders, displacement, bore x stroke, redline, induction, nitrous,
  water-meth, gearbox, mass, drivetrain, block temperature, sim frequency and
  the live tuning values — v1.8.0.
- **STYLE screen** — see Customization (v1.7.0).
- **Settings persistence** — `settings.cfg` next to the exe remembers audio
  trims, simulation frequency, toggles, traction control, theme, layout and
  the loaded engine; `SAVED ENGINE NOT FOUND` when it is gone — v1.3.1.
- **Video recording `[Insert]`** — H.264 1080p **with the game's audio** (AAC
  mono 44.1 kHz), real-time paced, BT.709 colors matching the screen, saved
  to `workspace\video_capture\engine_sim_video_capture_<date>_<time>.mp4`
  (FFmpeg based) — v1.4.2, audio + colors in v1.4.3.

## ENGINE BUILDER & script sandbox (v2.1.0)

- **ENGINE BUILDER (career)** — tune values instead of code: bore, stroke, rod
  length, compression height, chamber volume, redline, rev limit, turbulence,
  burn efficiency, intake flow, runner length, plenum volume, header primary,
  exhaust flow, exhaust volume, car mass, final drive + boost values (turbo
  system/boost/spool, supercharger, nitrous, water-meth — upgrade gated).
  `[-]` / `[+]` per row; the right panel explains what each value is and what
  higher / lower does; APPLY & TEST rebuilds + loads the car — v2.1.0.
- **SCRIPT EDITOR is a main-menu button** — free sandbox on its own copy
  (`assets/sandbox/editor_car.mr`), no upgrade checks — v2.1.0.
- **Scrollable in-depth GUIDE** — loaded from `assets/script_editor_guide.md`
  (what each value is, higher/lower); wheel over the guide scrolls it — v2.1.0.
- **Autocomplete preview** — the rest of the best Tab match is shown dimmed
  after the thin caret; status shows `TAB: name (1/3)` while cycling — v2.1.0.
- **MAIN MENU button** on the engine-viewer screens (1 & 2) — v2.1.0.
- **Piranha coding tutorial** — the sandbox guide is now a 13-section course:
  language basics, script anatomy, adding a turbo step by step, forced
  induction copy-paste blocks, value reference, common errors — v2.1.1.
- **Guide sections + drag scroll** — `[<] SECTION [>]` in the guide header
  jumps between sections; drag inside the guide scrolls it ~4x fast — v2.1.1.

## Career 2.0, garage & editor QoL (v2.2.0)

- **Missions run by the TEST DRIVER** — a `RUN` button on every mission row:
  dyno missions get an automatic dyno pull (the driver cranks the engine,
  engages the dynamometer and holds full throttle to the redline), the accel
  missions run the 1/4 mile / standing mile driver flow. Repeating a finished
  mission pays reward / 5 (min $50) — v2.2.0.
- **GARAGE — second car** — `HONDA B20 [STROKER, I4]` for $12,000: own stock
  script, own script copy, own tune values (`tune.c2.<id>`) and builder
  defaults; click to buy / switch — v2.2.0.
- **Editor QoL** — undo / redo (`Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+Z`), find
  bar (`Ctrl+F`: type, Enter = next, Esc = close), duplicate line (`Ctrl+D`),
  auto-close brackets and quotes — v2.2.0.
- **MAIN MENU button on every screen** (dash, engine view, engine + tach,
  keybinds, style, demos, audio, engine spec) and **dash quick buttons**
  (AUDIO, ENGINE SPEC, CAREER HUB in career) — v2.2.0.
- **[Tab] toggles dash <-> engine view only** — the other pages are behind
  the dash buttons — v2.2.0.
- **Bigger editor + guide fonts** — code 18 px, guide 13 / 15 px — v2.2.0.

## v2.2.1 — fixes, SETTINGS menu, audio sliders, DPI awareness

- **Editor Ctrl shortcuts work** — `ysKey::Code::Control` (what Raw Input
  reports for Ctrl) is now checked alongside LeftControl / RightControl —
  v2.2.1.
- **SETTINGS button on the main menu** — the audio mixer rows + a
  FULLSCREEN toggle; click outside to go back — v2.2.1.
- **Audio bars are sliders** — click / drag a bar for any value; [-] / [+]
  step by 1 % — v2.2.1.
- **ENGINE BUILDER HIGHER / LOWER texts** rewritten to say what changes in
  the engine (power band etc.) — v2.2.1.
- **Per-monitor DPI awareness** (PMv2) — no more stretched / blurry UI on
  monitors with Windows display scaling — v2.2.1.
- **Esc closes the find bar** (not the editor); undo / find state resets on
  script load; career missions force a standing start — v2.2.1.

## Career mode & script editor (v2.0.0)

- **Main menu** — the game opens on CREATIVE MODE (free sandbox) / CAREER
  MODE (progression) — v2.0.0.
- **Career mode** — stock Honda B18C5, $1500, a garage with 10 upgrades
  (turbocharger, supercharger, twin-scroll, VGT, nitrous, water-meth, race
  fuels, twincharging, sequential turbos, compound turbos) and 8 credit-paying
  events (dyno power, 0-60, 1/4 mile, standing mile, 0-300, 60-0 braking)
  that complete automatically from your results; saved in `career.txt` —
  v2.0.0.
- **In-game script editor** — syntax highlighting, line numbers, click-to-
  place cursor, typing with auto-indent, and `[APPLY & TEST]` (compile +
  load; restores the old script on a compile error) / `[RESET]` — v2.0.0.
  Compact letter spacing, free mouse-wheel scrolling, text selection (mouse
  drag, Shift+arrows, Ctrl+A, Ctrl+C/X/V) and Tab word completion with
  cycling through matches (Tab again) — v2.0.1.
- **Locked parts** — parts whose upgrade is not owned yet (`turbocharger(`,
  `supercharger(`, `twincharged(`, `sequential_turbo(`, `compound_turbo(`,
  `nitrous(`, `water_meth(`, `e85_fuel(`, `twin_scroll:`,
  `variable_geometry:`) are rejected by APPLY & TEST with
  `LOCKED PART: <NAME> - BUY IT IN THE CAREER GARAGE` — v2.0.0.
- **GUIDE panel** — 9 ready-made snippets that insert at the cursor (locked
  ones refuse), with an ON/OFF toggle (saved) for a plain editor — v2.0.0.

## Demo engines & docs

- **Demo engines 01–16** — 16 demos, **16 different engines** (rebuilt by
  hand in v1.8.0): EJ25 single-scroll, 2JZ twin-scroll, F136 VGT, LS roots,
  Chevrolet 454 twin-screw, Merlin centrifugal, Audi I5 twincharged, LFA V10
  vehicle dynamics, 412 T2 thermal & exhaust, BMW M52 sequential +
  water-meth, Audi I5 compound, Hayabusa turbo + nitrous, rally flat-4 AWD
  launch, Honda B18 FWD wheelspin, Kawasaki H2R supercharged and an odd-fire
  V6 turbo — `assets/engines/turbo-mod-demos/`.
- **SCRIPT_REFERENCE.md** — every script node / input of this version — v1.2.0.
- **CHANGELOG.md** — full change notes per version — v1.3.0.
- **FEATURES.md** — this file (added in v1.7.0).

