# ES2D Turbo Version — Script Reference

Every script value of the **ES2D Turbo Version** of Engine Simulator (v1.7.0):
what each node / input is, its default, and what it does to the engine.

This is the in-repo version of what the Engine Maker web tool showed in its
forms. An engine script (`.mr`, like `assets/engines/turbo-mod-demos/*.mr`)
is loaded through `assets/main.mr`:

```
import "engine_sim.mr"
import "themes/default.mr"
import "engines/turbo-mod-demos/10_bmw_m52_sequential.mr"

use_default_theme()
main()
```

Everything below is available inside any engine script with
`import "engine_sim.mr"` (no extra imports needed).

---

## Units & helpers

Script numbers are plain SI values scaled by `units.*`:

| Helper | Meaning |
|---|---|
| `units.rpm`, `units.sec`, `units.minute` | engine speed and time |
| `units.bar`, `units.atm`, `units.Pa`, `units.psi`, `units.inHg` | pressure |
| `units.deg`, `units.rad` | angle |
| `units.inch`, `units.mm`, `units.m`, `units.foot` | length |
| `units.L`, `units.cc`, `units.mL` | volume |
| `units.kg`, `units.g`, `units.lb` | mass |
| `units.N`, `units.lbf` | force |
| `units.lb_ft`, `units.Nm` | torque |
| `units.hp`, `units.kW`, `units.W` | power |
| `units.kJ`, `units.kJ / units.g` | energy / specific energy |
| `units.kg / units.L` | density |
| `units.thou` (thousandth of an inch) | valve lift |

Helper nodes:

| Helper | What it does |
|---|---|
| `celcius(x)` | converts °C to K (for `block_temperature`) |
| `k_carb(x)` | flow rating (cfm @ 28 inH2O) used by intake / exhaust flow rates |
| `k_28inH2O(x)` | the same flow scale, explicit 28 inH2O |
| `circle_area(d)` | π·d²/4 (used for cross-section areas) |
| `turbulence_to_flame_speed_ratio_default()` | default flame-speed curve of a fuel |
| `rod_moment_of_inertia(mass:…, length:…)`, `disk_moment_of_inertia(mass:…, radius:…)` | inertia helpers |

`label name(expr)` stores a named value; `function f(x) …` builds a sampled
curve (used for port flow, timing advance, fuel turbulence);

---

## `engine(...)` — the engine

| Input | Default | What it does |
|---|---|---|
| `params` | `engine_parameters()` | shared parameters block (name, redline, starter, fuel) |
| `name` | `params.name` | engine name shown in the app / Discord / dyno report |
| `redline` | `params.redline` | redline rpm (gauge marks, dyno sweep end) |
| `starter_speed` | `params.starter_speed` (200 rpm) | how fast the starter cranks the engine |
| `starter_torque` | `params.starter_torque` (200 lb-ft) | starter torque; too low / low speed can fail to fire |
| `dyno_min_speed` | `1000 * units.rpm` | where the dyno sweep starts (`[D]`) |
| `dyno_max_speed` | `redline` | highest dyno speed |
| `dyno_hold_step` | `100 * units.rpm` | rpm step of the dyno hold control (`[H]` + `[G]` + wheel) |
| `fuel` | `params.fuel` | fuel block (`fuel(...)` or a preset, see below) |
| `throttle_gamma` | `1.0` | response curve of the throttle (`1 − s^gamma`) |
| `throttle` | `direct_throttle_linkage(gamma: throttle_gamma)` | throttle model (or `governor(...)`) |
| `turbocharger` | `turbocharger(enabled: false)` | a turbo (see `turbocharger(...)`) |
| `supercharger` | `supercharger(enabled: false)` | a belt blower (see `supercharger(...)`) |
| `twincharged` | `twincharged(enabled: false)` | compound blower + turbo (series) |
| `sequential_turbo` | `sequential_turbo(enabled: false)` | sequential twin-turbo (primary + secondary) |
| `water_meth` | `water_meth(enabled: false)` | water-methanol injection |
| `simulation_frequency` | `10000` | physics steps per second (`[N]` + wheel changes it live) |
| `hf_gain` | `0.01` | high-frequency audio gain (`[B]` + wheel) |
| `jitter` | `0.5` | audio jitter |
| `noise` | `1.0` | audio noise |
| `pops_volume` | `1.0` | exhaust pops / crackle volume (0 = off) |
| `pops_sound` | `""` | custom pops sample (`""` = procedural / clip pool) |
| `two_step_volume` | `1.0` | 2-step loop volume |
| `two_step_sound` | `""` | custom 2-step loop wav (`""` = none) |
| `heat_transfer_coefficient` | `100.0` | chamber wall heat transfer (W/m²K), thermal model |
| `block_temperature` | `celcius(90)` | wall (block) temperature in K |
| `convolution` | `1.0` | exhaust impulse-response mix (1 = stock, 0 = dry) |
| `boost_limit` | `0.0` | **overboost protection** (new in v1.4.0): boost above this (Pa above ambient) makes the ECU cut spark until the boost drops below 90% of the limit. `0` = off. Part of the consequences pack (`[J]` toggles) |

`engine_parameters(...)` carries: `name`, `redline` (6000 rpm), `starter_speed`
(200 rpm), `starter_torque` (200 lb-ft), `fuel` (`fuel()`).


---

## `fuel(...)` — fuel chemistry & presets

| Input | Default | What it does |
|---|---|---|
| `name` | `"Gasoline [Default]"` | display name |
| `molecular_mass` | `100 * units.g` | molar mass of the fuel (mixture math) |
| `energy_density` | `48.1 * units.kJ / units.g` | energy released per gram burned |
| `density` | `0.755 * units.kg / units.L` | liquid density (fuel volume -> mass) |
| `molecular_afr` | `12.5` | stoichiometric air/fuel ratio in the sim's molecular units |
| `turbulence_to_flame_speed_ratio` | `turbulence_to_flame_speed_ratio_default()` | flame-speed vs turbulence curve |
| `max_burning_efficiency` | `0.8` | how completely the charge burns |
| `burning_efficiency_randomness` | `0.5` | cycle-to-cycle burn variation |
| `low_efficiency_attenuation` | `0.6` | how much poor mixtures lose efficiency |
| `max_turbulence_effect` | `2.0` | turbulence boost on flame speed |
| `max_dilution_effect` | `10.0` | how much exhaust dilution slows the burn |
| `charge_cooling` | `0.0` | **evaporative charge cooling in K** — cools the intake charge (denser -> more power) |
| `octane` | `0.0` | **octane rating for the knock model** (new in v1.4.0): knock starts when `(pressure ratio − 1) × (charge temp / 298.15)²` exceeds `0.0137 × octane`. `0` = knock model off for this fuel |

**Fuel presets** (`es/part-library/parts/fuels.mr`, use as `fuel: e85_fuel()`):

| Preset | Energy | AFR | Max burn eff. | Charge cooling | Octane |
|---|---|---|---|---|---|
| `pump_gasoline_fuel()` | 48.1 kJ/g | 12.5 | 0.80 | 0 K | 91 |
| `race_gas_fuel()` — 100 octane | 48.6 kJ/g | 12.2 | 0.92 | 3 K | 100 |
| `e85_fuel()` — 85% ethanol | 33.2 kJ/g | 8.3 | 0.90 | 12 K | 105 |
| `methanol_fuel()` — M100 | 19.9 kJ/g | 5.5 | 1.00 | 25 K | 120 |

**Consequences pack (new in v1.4.0):** with `octane` set on the fuel and/or
`boost_limit` on the engine, the ECU fights back: knock drops up to 85% of
the sparks (power loss + stutter) and overboost cuts all sparks until the
boost falls back. Both only act when configured (0 = off), so existing
scripts are unaffected. The app's `[J]` key turns the whole pack off/on
(for tuning without the cuts) and the choice is saved in `settings.cfg`.


---

## `turbocharger(...)` — exhaust-driven turbo

Core boost / spool:

| Input | Default | What it does |
|---|---|---|
| `enabled` | `true` | off = the turbo does nothing |
| `twin_scroll` | `false` | split-scroll turbine: earlier onset, ~30% faster spool |
| `variable_geometry` | `false` | VGT vanes: earliest onset / fastest spool + stronger part-throttle boost |
| `max_boost` | `0.7 * units.bar` | boost target above ambient at full spool |
| `spool_start_rpm` | `2500 * units.rpm` | where boost starts building |
| `spool_full_rpm` | `5500 * units.rpm` | where the target reaches full boost |
| `spool_time` | `0.8 * units.sec` | time constant to spool up |
| `decay_time` | `0.5 * units.sec` | time constant to lose spool off-throttle |
| `compressor_efficiency` | `0.72` | compressor efficiency (charge heat, drive loss) |
| `intercooler_efficiency` | `0.65` | 0 = no intercooler (hot charge), 1 = charge back to ambient |
| `intercooler_pressure_drop` | `0.045` | fraction of boost lost across the intercooler |
| `ambient_pressure` | `1.0 * units.atm` | ambient for this stage |
| `ambient_temperature` | `298.15` (K) | ambient for this stage |

Geometry (a simplified spool model — all neutral at the defaults):

| Input | Default | What it does |
|---|---|---|
| `turbine_ar` | `0.82` | A/R: smaller -> earlier, quicker spool but chokes the top end |
| `turbine_inducer`, `turbine_exducer` | `50`, `45` mm | turbine wheel size: bigger = more inertia, later onset; exducer sets flow capacity |
| `compressor_inducer`, `compressor_exducer` | `45`, `58` mm | compressor wheel: bigger = more inertia; inducer sets flow capacity |
| `compressor_blade_count` | `12` | blade count (also the drawn wheel) |
| `compressor_splitter_count` | `9` | splitter blades (map detail) |
| `ported_shroud` | `0.20` | ported shroud widens the map to the left: surge flow is lowered by `0.5 × ported_shroud` |
| `compressor_surge_flow`, `compressor_choke_flow` | `0.16`, `1.08` | the compressor map: surge line / choke flow, as fractions of the wheel's rated flow (see "Compressor map" below) |
| `compressor_map_curvature` | `0.72` | compressor map shape (reserved, visual only) |
| `charge_volume` | `6.0 * units.L` | charge pipe volume |
| `charge_pressure_response` | `0.085 * units.sec` | charge pipe pressure time constant |
| `charge_duct_inertia`, `charge_duct_damping` | `0.14`, `0.28` | charge air dynamics |
| `intercooler_thermal_response` | `4.5 * units.sec` | intercooler heat-soak time constant (heat-up; cooling down is 2× slower) |
| `intercooler_heat_soak` | `0.35` | how much of the intercooler efficiency is lost at full heat soak (0 = no soak, 1 = IC useless when soaked) |
| `intercooler_water_air` | `false` | water-air core: much more thermal mass — soaks and recovers ~2.5× slower |

**Compressor map (physics, new in v1.3.0):** the compressor is treated as a
wheel with a rated flow that scales with `compressor_inducer`² and the tip
speed at `max_shaft_speed`. The engine's corrected air flow divided by that
rated flow is the map's x-axis:

- flow **above `compressor_choke_flow`** — the wheel is choked: the boost
  target is scaled down (`choke / flow`) and the compressor efficiency drops
  (hotter charge). A small wheel on a big engine loses top-end boost.
- flow **left of the surge line** (`compressor_surge_flow`, raised by the
  pressure ratio, lowered by `ported_shroud`) while making real boost
  (PR > 1.25, spool > 0.2) — the compressor surges: the spool is dumped and
  the boost collapses in pulses (throttle snapped shut at boost, or a turbo
  too big for the engine). Fitting a blow-off valve (`blow_off_valve` > 0)
  vents the charge on lift-off and prevents the surge.
- the audio's `surge_threshold` / `surge_strength` stay as separate sound
  tuning for the "stutututu" flutter.


Wastegate / blow-off / electronic boost control:

| Input | Default | What it does |
|---|---|---|
| `wastegate_spring` | `0.58` | wastegate cracking pressure (fraction of target) |
| `wastegate_response` | `0.055 * units.sec` | wastegate actuator response |
| `wastegate_bypass` | `0.75` | how much exhaust the gate can divert |
| `wastegate_start` | `0.82` | spool fraction where the gate starts opening |
| `blow_off_valve` | `0.0` | BOV size (0 = none) |
| `blow_off_valve_area`, `blow_off_spring`, `blow_off_recirculation` | `1.0`, `0.08`, `0.0` | BOV behaviour |
| `boost_controller` | `false` | electronic boost control on/off |
| `boost_controller_gain` | `1.0` | EBC gain — faster spool |
| `boost_controller_response` | `0.08 * units.sec` | EBC actuator response |
| `boost_gear_1` … `boost_gear_6` | `1.0` | per-gear boost target multiplier (0..2) |
| `shaft_inertia`, `turbine_drive`, `compressor_load` | `1.0`, `3.0`, `0.55` | shaft dynamics |
| `bearing_friction`, `windage_friction` | `0.18`, `0.35` | shaft losses |
| `max_shaft_speed` | `160000 * units.rpm` | shaft speed cap |

**Exhaust side, boost creep, wastegate, surge (new in v1.2.0):**

| Input | Default | What it does |
|---|---|---|
| `exhaust_backpressure` | `0.0` | how restrictive the turbine side is (0 = free exhaust, 1 = realistic, up to 2). Costs boost at high rpm (pumping loss) and raises the modeled turbine inlet pressure |
| `boost_creep` | `0.0` | fraction of extra boost the wastegate can no longer control at high rpm (0..1): boost climbs above `max_boost` toward `(1 + boost_creep) × max_boost` |
| `creep_start_rpm` | `4500 * units.rpm` | rpm where the creep starts; full creep at `spool_full_rpm` (or +1000 rpm if that is lower) |
| `external_wastegate` | `false` | screamer pipe: wastegate sound is much louder/sharp and the boost creep is halved |
| `surge_threshold` | `0.20` | minimum spool fraction at which lifting the throttle makes the compressor surge ("stutututu") |
| `surge_strength` | `1.0` | scales the surge/flutter layer loudness |

Audio:

| Input | Default | What it does |
|---|---|---|
| `whistle_volume` | `0.25` | turbo whistle loudness |
| `surge_volume` | `0.45` | compressor surge/flutter loudness |
| `compressor_whoosh_volume` | `0.35` | induction whoosh |
| `turbine_rush_volume` | `0.35` | exhaust rush |
| `bearing_volume` | `0.08` | bearing hiss |
| `blade_pass_volume` | `0.12` | blade-pass tone |
| `wastegate_volume` | `0.15` | wastegate bleed (×6 louder with `external_wastegate`) |
| `blow_off_volume` | `0.30` | blow-off "psshh" (only plays when `blow_off_valve` > 0) |
| `audio_volume`, `spool_volume`, `flutter_volume` | `1.0` | master / spool layers / flutter layer |
| `whistle_min_frequency`, `whistle_max_frequency` | `250`, `1500` Hz | whistle pitch range |
| `whistle_pitch_scale` | `1.0` | overall whistle pitch |
| `surge_frequency` | `15.0` | flutter pulse rate (Hz) |
| `surge_decay_time` | `0.45 * units.sec` | flutter decay |
| `surge_sound`, `blow_off_sound` | `""` | sample paths (`""` = generated) |
| `surge_sound_min_speed` | `0.75` | playback speed of the surge sample at full spool |

Looks (cosmetic only):

| Input | Default | What it does |
|---|---|---|
| `position_x`, `position_y` | `0.0` | graphic offset from crank center (m); both 0 = auto layout |
| `visual_scale` | `1.0` | graphic size |


---

## `supercharger(...)` — belt-driven blower

| Input | Default | What it does |
|---|---|---|
| `enabled` | `true` | on/off |
| `type` | `"roots"` | `"roots"`, `"twin-screw"` (linear with rpm) or `"centrifugal"` (boost with rpm²) |
| `max_boost` | `0.7 * units.bar` | boost target |
| `boost_start_rpm`, `boost_full_rpm` | `1500`, `5500` rpm | rpm range over which boost builds |
| `compressor_efficiency` | `0.72` | compressor efficiency |
| `intercooler_efficiency` | `0.65` | intercooler efficiency |
| `drive_loss` | `1.0` | belt drag multiplier (0 = free-spinning; 1 = full parasitic loss) |
| `bypass_valve` | `0.0` | bypass valve max opening (0 = none, 1 = full) |
| `bypass_start_rpm`, `bypass_full_rpm` | `3500`, `5500` rpm | where the bypass opens (lets a turbo take over, e.g. twincharging) |
| `compressor_inducer`, `compressor_exducer` | `45`, `58` mm | wheel size (capacity / inertia) |
| `compressor_blade_count` | `12` | blade count (graphics/audio) |
| `whistle_volume`, `whistle_min_frequency`, `whistle_max_frequency`, `whistle_pitch_scale` | `0.25`, `250`, `1500`, `1.0` | blower whine |
| `blow_off_volume`, `audio_volume`, `spool_volume`, `blow_off_sound` | `0.30`, `1.0`, `1.0`, `""` | other audio |
| `position_x`, `position_y`, `visual_scale` | `0.0`, `0.0`, `1.0` | placement / size (cosmetic) |

## `twincharged(...)` — blower + turbo in series

| Input | Default | What it does |
|---|---|---|
| `enabled` | `true` | on/off |
| `supercharger` | `supercharger(enabled: false)` | low-pressure belt stage (its bypass hands over to the turbo) |
| `turbocharger` | `turbocharger(enabled: false)` | high-pressure turbo stage |

The two stages are compounded: their pressure ratios multiply (not just
their boost adding).

## `sequential_turbo(...)` — sequential twin-turbo (new in v1.2.0)

A small **primary** turbo makes boost from low rpm; a big **secondary** is
kept pre-spooled and joins in around the transition rpm. The primary fades
back as the secondary takes over, so the boost curve is: early boost → plateau
→ second surge.

| Input | Default | What it does |
|---|---|---|
| `enabled` | `true` | on/off |
| `primary` | `turbocharger(enabled: false)` | low-rpm stage. Tune with its own `max_boost`, `spool_start_rpm`, `spool_full_rpm`, … |
| `secondary` | `turbocharger(enabled: false)` | high-rpm stage (its own boost curve) |
| `transition_rpm` | `4200 * units.rpm` | rpm where the secondary gate starts to open (the primary starts phasing down here) |
| `transition_width` | `1200 * units.rpm` | width of the hand-off: full secondary by `transition_rpm + transition_width` (smoothstep) |
| `pre_spool` | `0.2` | how much the secondary is kept pre-spooled before its transition (spool fraction; 0 = old-school laggy big turbo) |

Total boost = primary boost + secondary boost × gate. Extra keywords like
`backpressure`, `creep`, `external_wastegate`, `surge_*` go on the stage
turbochargers. See `assets/engines/turbo-mod-demos/10_bmw_m52_sequential.mr`.

```
sequential_turbo: sequential_turbo(
    primary: turbocharger(enabled: true, max_boost: 0.45 * units.bar,
        spool_start_rpm: 1100 * units.rpm, spool_full_rpm: 2900 * units.rpm),
    secondary: turbocharger(enabled: true, max_boost: 0.75 * units.bar,
        spool_start_rpm: 2600 * units.rpm, spool_full_rpm: 5200 * units.rpm),
    transition_rpm: 4200 * units.rpm,
    transition_width: 1200 * units.rpm,
    pre_spool: 0.25
),
```

## `compound_turbo(...)` — two turbos in series (new in v1.3.0)

A low-pressure turbo feeds a high-pressure turbo (like twincharging, but both
stages are exhaust-driven). The two stages are compounded: their pressure and
temperature ratios multiply instead of the boosts adding — e.g. a 0.45 bar
stage feeding a 0.50 bar stage makes ~1.1 bar at the manifold, not 0.95.

| Input | Default | What it does |
|---|---|---|
| `enabled` | `true` | on/off |
| `low_pressure` | `turbocharger(enabled: false)` | the first stage (sees ambient air) |
| `high_pressure` | `turbocharger(enabled: false)` | the second stage (feeds the engine) |

Each stage is a normal `turbocharger(...)` (its own boost curve, wastegate,
intercooler, audio, …). See `assets/engines/turbo-mod-demos/11_audi_i5_compound.mr`.

```
compound_turbo: compound_turbo(
    low_pressure: turbocharger(enabled: true, max_boost: 0.45 * units.bar,
        spool_start_rpm: 1200 * units.rpm, spool_full_rpm: 3600 * units.rpm),
    high_pressure: turbocharger(enabled: true, max_boost: 0.50 * units.bar,
        spool_start_rpm: 1800 * units.rpm, spool_full_rpm: 5200 * units.rpm,
        intercooler_water_air: true)
),
```

## `water_meth(...)` — water-methanol injection (new in v1.2.0)

Sprays a water/methanol mix into the charge pipe above a boost threshold.
The evaporating mix cools the charge (denser air = more power) and the tank
drains while it sprays (a full tank typically lasts a couple of minutes of
full boost; when it is empty the cooling stops).

| Input | Default | What it does |
|---|---|---|
| `enabled` | `true` | on/off |
| `start_boost` | `0.4 * units.bar` | boost where the pump starts spraying (progressive ramp) |
| `full_boost` | `0.8 * units.bar` | boost where the spray reaches full flow |
| `cooling` | `35.0` | K of charge cooling at full flow (roughly +10–15% charge density) |
| `tank_capacity` | `4.0 * units.L` | tank volume |
| `spray_rate` | `0.25 * units.L / units.minute` | consumption at full flow |


---

## `nitrous(...)` — nitrous oxide shot (new in v1.5.0)

A wet N2O shot into the intake, used as `nitrous: nitrous(...)` on
`engine(...)`. In the app **`[N6]` arms** the bottle and **holding `[N7]`
sprays**: the gas (N2O → 50% O2 / 50% N2, twice the oxygen density of air)
goes into the intake as an oxygen-rich stoichiometric charge — more fuel
burns (≈ +100 hp at the default flow on the 2JZ demo) — and cools the charge.
The bottle drains while firing and the dash shows a **NITROUS** gauge
(bottle %); `NITROUS EMPTY` when it runs dry.

| Input | Default | What it does |
|---|---|---|
| `enabled` | `true` | on/off |
| `bottle_mass` | `4.5 * units.kg` | N2O in the bottle (kg); drains at `flow_rate` |
| `flow_rate` | `0.045` | kg/s at full flow — 0.045 ≈ a 100 hp shot |
| `cooling` | `30.0` | K of charge cooling at full flow |


---

## `ignition_module(...)` — ignition, rev limiter, 2-step launch control

| Input | Default | What it does |
|---|---|---|
| `timing_curve` | (required `function`) | ignition advance (° before TDC) vs rpm |
| `rev_limit` | `7000 * units.rpm` | hard rev limiter |
| `limiter_duration` | `0.5 * units.sec` | how long the limiter cuts spark each time it hits |
| `two_step_rpm` | `4000 * units.rpm` | 2-step launch limiter rpm (toggled in-game with `[L]`) |

In-game launch-control tuning (new in v1.2.0): **`[Page Up]` / `[Page Down]`**
raise / lower the 2-step rpm by 100 (hold `[Shift]` for 500 rpm steps); the
new value is shown in the log line. `[L]` toggles the 2-step on/off.

## Throttle: `direct_throttle_linkage(...)` / `governor(...)`

| Node | Input | Default | What it does |
|---|---|---|---|
| `direct_throttle_linkage` | `gamma` | `1.0` | pedal-to-plate curve: plate closedness = 1 − s^gamma |
| `governor` | `min_speed`, `max_speed` | `1.0`, `1.0` | speed range the governor holds |
| | `min_v`, `max_v` | `−2.0`, `2.0` | throttle command range |
| | `k_s`, `k_d`, `gamma` | `1.0`, `300.0`, `0.1` | PID speed control gains / response curve |

## `intake(...)` — intake plenum & runners

| Input | Default | What it does |
|---|---|---|
| `parameters` | `intake_parameters()` | reusable parameter block |
| `plenum_volume` | `2.0 * units.L` | plenum volume |
| `plenum_cross_section_area` | `100 * units.cm2` | plenum cross-section |
| `intake_flow_rate` | `0` | inlet flow restriction (0 = none) |
| `idle_flow_rate` | `0` | idle bypass flow |
| `molecular_afr` | `12.5` | fuelling target (air/fuel ratio) |
| `idle_throttle_plate_position` | `0.975` | throttle plate closedness at idle |
| `throttle_gamma` | `2.0` | throttle curve inside the intake model |
| `runner_length` | `4.0 * units.inch` | intake runner length (resonance / ram) |
| `runner_flow_rate` | `k_carb(200)` | runner flow capacity |
| `velocity_decay` | `0.25` | velocity decay in the plenum |

An intake is attached to cylinders with `.add_intake(...)`; cylinder banks /
heads take `intake:` references (see the demo engines).

## `exhaust_system(...)` — exhaust & muffler model

| Input | Default | What it does |
|---|---|---|
| `parameters` | `exhaust_system_parameters()` | reusable parameter block |
| `volume` | `100 * units.L` | muffler / pipe volume |
| `length` | `volume / collector_cross_section_area` | exhaust length |
| `collector_cross_section_area` | `circle_area(2.0 * units.inch)` | collector area |
| `outlet_flow_rate` | `k_carb(1000)` | tailpipe flow limit |
| `primary_tube_length` | `10 * units.inch` | primary tube length |
| `primary_flow_rate` | `k_carb(100)` | primary tube flow limit |
| `audio_volume` | `1.0` | exhaust loudness |
| `velocity_decay` | `1.0` | gas velocity decay |
| `backflow_atmospheric_mixing` | `0.0` | mixing at the outlet during backflow |
| `impulse_response` | (node) | convolution IR: `impulse_response(filename: "…", volume: 1.0)` |

`impulse_response(filename, volume)`: convolution sample + volume.

## `transmission(...)`

| Input | Default | What it does |
|---|---|---|
| `max_clutch_torque` | `1000 * units.lb_ft` | clutch torque capacity |
| `max_clutch_flex` | `5 * units.deg` | clutch flexibility |
| `limit_clutch_flex` | `true` | clamp the flex |
| `clutch_stiffness` | `100 * units.lb_ft / units.deg` | clutch spring rate |
| `clutch_damping` | `1.0` | clutch damping |
| `simulate_flex` | `false` | simulate clutch flex at all |
| `auto_shift` | `false` | auto-shift (sequential gearbox mode) on at load — `[P]` toggles it live (new in v1.3.0) |
| `upshift_rpm` | `0.0` | auto-shift upshift rpm (`0` = 96% of the redline) |
| `downshift_rpm` | `0.0` | auto-shift downshift rpm (`0` = ~53% of the upshift rpm; a downshift is skipped if the lower gear would over-rev past 98% of the redline) |

## `vehicle(...)` (driving simulator vehicle model)

| Input | Default | What it does |
|---|---|---|
| `mass` | `1000 * units.kg` | vehicle mass |
| `drag_coefficient` | `0.25` | aero drag |
| `cross_sectional_area` | `72 in × 72 in` | frontal area |
| `diff_ratio` | `3.42` | final drive |
| `tire_radius` | `10 * units.inch` | tire radius |
| `rolling_resistance` | `2000` | rolling resistance |
| `stiffness`, `damping`, `max_flex`, `limit_flex`, `simulate_flex` | `50 lb-ft/deg`, `1.0`, `30 deg`, `true`, `false` | driveline flex |
| `max_brake_force`, `max_brake_torque` | `5000 N`, `600 lb-ft` | brakes |
| `coeff_static_friction`, `coeff_dynamic_friction` | `0.7`, `0.49` | **tire grip (simulated since v1.4.0)**: the driveline cannot push harder than `mu × m × g × f` (f = effective radius through the current gear); past the static grip the tires spin on the dynamic grip → wheelspin |
| `traction_control` | `0.0` | **traction control strength** (new in v1.4.0): while the tires spin the simulator cuts engine torque by dropping this fraction of the sparks (sized by the slip speed) — `0.5` = half, `1.0` = full traction control. The throttle plate is not touched (full throttle stays full throttle, like a real car's TC). `[Left]` / `[Right]` adjust it live (saved in `settings.cfg`) |
| `wheel_base`, `track`, `center_of_mass`, `weight_transfer_bias` | `70 in`, `60 in`, `3 in`, `0.0` | **weight transfer (simulated since v1.5.0)**: `weight_transfer_bias` is the share of the weight on the driven axle at rest — `0.0` = auto by `drivetrain_layout` (RWD/AWD 1.0, FWD 0.62); explicitly set values work as before (1.0 = the pre-1.5.0 behaviour) — and `center_of_mass` the CG height: `N/(mg) = bias ± (center_of_mass / wheel_base) · a/g` (+ for RWD, − for FWD, AWD always 1) — accelerating loads the rear / unloads the front. `track` is accepted for compatibility |
| `drivetrain_layout` | `0.0` | **drivetrain layout (new in v1.7.0)**: `0` = RWD (default), `1` = FWD (the front axle drives; acceleration unloads it, bias 0.62 by default), `2` = AWD (every wheel is driven: the whole weight grips, load factor 1 — no wheelspin). Demos 13 / 14 show the difference |


---

## Engine hardware nodes

### `crankshaft(...)` (also `crankshaft_parameter_defaults` / `parameters`)
`throw` (crank radius = stroke/2), `flywheel_mass`, `mass`, `friction_torque`
(crank drag), `moment_of_inertia` (total rotating inertia — the single biggest
factor for how fast the engine revs), `position_x`, `position_y`, `tdc` (TDC
angle offset). Add journals with `.add_rod_journal(rj)`.

### `rod_journal(angle: …)`
One crank pin: `angle` is its phase (e.g. 0°, 120°, 240°, …) — sets the
firing order and crank layout.

### `connecting_rod_parameters(...)` → `connecting_rod(params)` (also `parameters`)
`mass`, `moment_of_inertia`, `center_of_mass`, `length` (rod length),
`slave_throw` (offset crank for a slave rod, e.g. V engines).

### `piston_parameters(...)` → `piston(params, blowby: …)` (also `parameters`)
`mass`, `blowby` (leak rate, e.g. `k_28inH2O(0.1)`), `compression_height`
(pin height below crown), `wrist_pin_position` / `wrist_pin_location`,
`displacement` (valve relief volume).

### `cylinder_bank_parameters(...)` → `cylinder_bank(params, angle: …)`
`angle` (0 = inline, 90 = V), `bore`, `deck_height`, `position_x`,
`position_y`, `display_depth` (0.5). Add cylinders with:

```
b0.add_cylinder(
    piston: piston(piston_params, blowby: k_28inH2O(0.1)),
    connecting_rod: connecting_rod(cr_params),
    rod_journal: rj0,
    intake: intake,
    exhaust_system: exhaust0,
    ignition_wire: wires.wire1,
    primary_length: spacing * 5,     // exhaust primary length
    sound_attenuation: 0.9
)
```

Cylinder indexing in `add_cylinder` order defines the firing order (with the
journal angles).

### `cylinder_head(...)` / `generic_cylinder_head(...)` (also `cylinder_head_parameters`)
`chamber_volume`, `intake_runner_volume`, `intake_runner_cross_section_area`,
`exhaust_runner_volume`, `exhaust_runner_cross_section_area`,
`intake_port_flow` / `exhaust_port_flow` (functions of valve lift in
`units.thou` built with `.add_flow_sample(lift, k_28inH2O(cfm))`),
`flip_display`, and a `valvetrain` (or `intake_camshaft`/`exhaust_camshaft`
for `cylinder_head`). Attach with `b0.set_cylinder_head(head(...))`.

### `camshaft_parameters(...)` → `camshaft(params)` (also `parameters`)
`advance` (cam advance in degrees), `base_radius`, `lobe_profile` (function
from `harmonic_cam_lobe(...)` or a library lobe profile).

`harmonic_cam_lobe(duration_at_50_thou: … * units.deg, gamma: …, lift: … * units.mm, steps: …)`:
builds a smooth cam lobe with the given duration at 0.050" lift and peak lift.

### `standard_valvetrain(intake_camshaft: …, exhaust_camshaft: …)`
Basic 2-cam valvetrain. `vtec_valvetrain(...)` adds a second cam profile that
switches in above `min_rpm` (5800 rpm), `min_speed` (10 mph),
`manifold_vacuum` (1 atm − 5 inHg) and `min_throttle_position` (0.3):
`vtec_intake_camshaft`, `vtec_exhaust_camshaft`, `intake_camshaft`,
`exhaust_camshaft`.

### `function(...)` — sampled curve
`function(step)` + `.add_sample(x, y)` / `.add_flow_sample(lift, flow)`:
turns discrete points into a smooth lookup. Used for timing curves, port
flow, fuel flame-speed curves.

### `cylinder_friction_parameters(...)`
`friction_k`, `breakaway_friction`, `breakaway_friction_velocity`,
`viscous_friction_coefficient` — ring / bore friction model.

## Wiring actions

| Action | What it does |
|---|---|
| `set_engine(engine)` | sets the engine `main` simulates |
| `set_vehicle(vehicle)` | sets the driving-sim vehicle |
| `set_transmission(transmission)` | sets the gearbox |
| `.add_gear(ratio)` | adds a gear to a transmission (returns the transmission) |
| `engine.add_ignition_module(ignition_module(...))` | adds the ignition module (and wires) |
| `crankshaft.add_rod_journal(rj)` | adds a journal |
| `bank.add_cylinder(...)` | adds a cylinder (see above) |
| `bank.set_cylinder_head(head)` | sets the head on a bank |
| `ignition_module.connect_wire(wire, angle)` | wires a plug to the distributor |

## Part library (ready-made parts)

| File | Public nodes |
|---|---|
| `parts/fuels.mr` | `pump_gasoline_fuel()`, `race_gas_fuel()`, `e85_fuel()`, `methanol_fuel()` |
| `parts/heads.mr` | `chevy_bbc_peanut_port_head`, `edelbrock_6055_rectangle_port`, `generic_small_engine_head` |
| `parts/intakes.mr` | `chevy_bbc_stock_intake`, `performer_rpm_intake` |
| `parts/camshafts.mr` | `chevy_454_stock_camshaft`, `comp_cams_magnum_11_450_8`, `comp_cams_magnum_11_470_8`, builders: `chevy_bbc_camshaft_builder`, `vtwin_camshaft_builder`, `vtwin90_camshaft_builder` |
| `parts/cam_lobes.mr` | `stock_454_intake_lobe_profile`, `stock_454_exhaust_lobe_profile`, `comp_cams_magnum_11_450_8_lobe_profile`, `comp_cams_magnum_11_470_8_lobe_profile` |
| `parts/ignition_modules.mr` | `chevy_bbc_distributor`, `chevy_sbc_distributor`, `vtwin90_distributor`, `single_cylinder_distributor` |


---

## In-game controls

| Key | What it does |
|---|---|
| `[Q]` / `[W]` / `[E]` / `[R]` | speed control 1% / 10% / 20% / 100% (WOT); hold `[Space]` + mouse wheel for fine throttle |
| `[S]` | starter (hold to crank) |
| `[A]` | ignition on/off |
| `[D]` | dynometer engage / disengage. A full pull to the redline records `<engine>_dyno.txt` next to the engine script (peaks + a row per 500 rpm) |
| `[H]` | dyno hold on/off; `[G]` + mouse wheel sets the hold speed |
| `[K]` | anti-lag (holds turbo spool off throttle) |
| `[L]` | 2-step launch limiter on/off |
| `[Page Up]` / `[Page Down]` | 2-step rpm +/− 100 rpm (`[Shift]` = ±500) — new in v1.2.0 |
| `[P]` | auto-shift (sequential gearbox mode) on/off — **new in v1.3.0** |
| `[O]` | exhaust cutout open/closed — **new in v1.3.0** |
| `[I]` | intercooler sprayer on/off (cools the heat soak back out) — **new in v1.4.0** |
| `[J]` | consequences pack on/off (knock + overboost cut) — **new in v1.4.0** |
| `[Left]` / `[Right]` | traction control − / + 10% (0.00 … 1.00) — **new in v1.4.0** |
| `[` / `]` | previous / next demo engine in `turbo-mod-demos/` — **new in v1.4.0** |
| `[N6]` / hold `[N7]` | nitrous: arm the bottle / spray — **new in v1.5.0** |
| `[N8]` | test driver: automatic acceleration run (stage, launch, shifts, stop) — **new in v1.5.0** |
| `[N9]` | dyno ghost: previous pull behind the torque/power graph on/off — **new in v1.5.0** |
| `[Up]` / `[Down]` | shift up / down |
| `[T]` / `[U]`, `[Shift]`, `[Y]` | clutch disengage / engage, clutch pressed, hold `[Y]` to freeze the clutch position |
| `[.]` (hold) | brakes |
| `[Z]` `[X]` `[C]` `[V]` `[B]` `[N]` | volume, convolution, high-frequency gain, low-frequency noise, high-frequency noise, simulation frequency (hold `[Space]` + wheel for fine steps) |
| `[M]` `[,]` | render layer next / previous |
| `[1]`–`[5]` (hold) | slow motion 1/10 … 1/1000 speed |
| `[F1]` / `[F2]`, `[F3]` | rotate the engine view, reset its angle |
| `[Tab]` | cycle screens: dash → engine view → engine + tach → keybinds → **style** → **demos** → dash (style/demos **new in v1.7.0**) |

The old `[F4]` / `[F5]` theme/layout cycling keys were **removed in v1.7.0**:
themes and layouts are picked on the **STYLE screen** (the STYLE button on
the dash, or `[Tab]`), demos on the **DEMOS screen**.
| `[F]`, `[Insert]`, `[Escape]` | fullscreen, start/stop **video recording** (H.264 + AAC audio; saves `workspace\video_capture\engine_sim_video_capture_<date>_<time>.mp4`, relative to `bin\`; windowed needs an even window width), quit |

**Keybinds screen (new in v1.3.0):** the **KEYBINDS** button next to
LOAD ENGINE on the dash (also reachable with `[Tab]`) opens a full page that
lists every key and what it does. Click anywhere on the page or press `[Tab]`
to go back.

**Shift light (new in v1.3.0):** the tachometer frame turns orange from 94%
of the redline and flashes red from 98.5% (the LED sits in the top-left
corner of the dial).

**Settings persistence (new in v1.3.1):** the game saves `settings.cfg` next
to the exe and restores it on the next start — the audio trims
(`[Z]` volume, `[X]` convolution, `[C]` hf gain, `[V]` lf noise, `[B]` hf
noise), the simulation frequency `[N]`, the auto-shift `[P]` and exhaust
cutout `[O]` toggles, the consequences toggle `[J]`, the traction control
value, the theme and layout (picked on the STYLE screen), and the loaded
engine script. If
the saved engine no longer exists the game shows `SAVED ENGINE NOT FOUND:
<path>` and loads no engine. Delete `settings.cfg` to reset to script
defaults.

**Themes & layouts — the STYLE screen (new in v1.7.0):** one page with
every theme and every layout as a card; click a card to apply it (the
screen then returns to the dash, v1.7.1), click outside the cards (or
`[Tab]`) to go back. Theme cards show the palette
swatches; layout cards show a preview (a `<name>.png` next to the
`.layout` if there is one, otherwise a cluster schematic). Opening the
screen re-scans the folders: themes found in `assets/themes/*.mr`
(Default, Amateur, Bubble Gum, Minimalistic, Night Vision, Paper, plus any
theme file you drop in — compiled on demand, recompiled when the folder
changed, the file name gives the display name: `my_theme.mr` -> "My
Theme") and the layouts: the 14 built-in presets (Default, Engine Wall,
Dyno Sheet, Half & Half, Engine Top, Right Column, Wide Engine, Center
Stage, Left Dash, Bottom Dash, Dyno + Engine, Tiny Tach, Tuner, Tach Only)
followed by the custom `assets/layouts/*.layout` files. The choices are
saved **by name** in `settings.cfg` (`theme=Night Vision`,
`layout=Race Dash`).

A theme file is a normal script with one `public node`:

```mr
import "engine_sim.mr"
unit_names units()
public node use_my_theme {
    set_application_settings(
        color_background: 0x0E1012, color_foreground: 0xFFFFFF,
        color_shadow: 0x0E1012, color_highlight1: 0xEF4545,
        color_highlight2: 0xFFFFFF, color_pink: 0xF394BE,
        color_red: 0xEE4445, color_orange: 0xF4802A,
        color_yellow: 0xFDBD2E, color_blue: 0x77CEE0,
        color_green: 0xBDD869
    )
}
```

A layout file (`assets/layouts/*.layout`, plain text, `#` comments) builds
on the Default preset and moves or hides any block or individual gauge:

```
# element <id> <x> <y> <w> <h>   fractions of the window, origin bottom-left
# hide <id> / show <id>
# color <id> 0xRRGGBB            accent colour (new in v1.7.0)
hide mixer_cluster
hide perf_cluster
element ignition 0.0 0.4444 0.3333 0.3333
color tach 0xFF6600
```

`color <id> 0xRRGGBB` (new in v1.7.0) gives an element its own **accent
colour**: the element draws in that colour instead of the theme foreground
(text, frames, needles). A cluster's accent is handed down to its gauges
unless they have their own. A `<name>.png` next to the `.layout` is shown
as its thumbnail on the STYLE screen.

Element ids — blocks: `engine_view`, `right_cluster`, `osc_cluster`,
`perf_cluster`, `load_cluster`, `mixer_cluster`, `info_cluster`; right
cluster: `tach`, `speed`, `ignition`, `throttle`, `afr`, `fuel`, `manifold`,
`boost`, `air_scfm`, `vol_eff`, `egt`, `backpressure`, `nitrous`;
performance cluster: `perf_fps`, `perf_rt_dt`, `perf_inv_speed`,
`perf_latency`, `perf_in_buffer`, `perf_frequency`; load-sim cluster:
`load_indicators`, `load_clutch`, `load_gear`, `load_dyno_speed`,
`load_torque`, `load_power`; mixer: `mixer_vol`, `mixer_conv`,
`mixer_hf_gain`, `mixer_lf_noise`, `mixer_hf_noise`, `mixer_level`. A gauge
only shows while its cluster does; moving a cluster carries its
(un-overridden) gauges along proportionally. Two example layouts ship with
the game: `race_dash.layout` and `clean_dash.layout`.

**DEMOS screen (new in v1.7.0):** the demo engine browser — every engine in
`assets/engines/turbo-mod-demos/` with its script name and file name;
click a row to load it (the DEMOS button on the dash, or `[Tab]`).

**IMPORT THEME / IMPORT LAYOUT buttons (new in v1.6.0):** the info panel
button grid (3x2 since v1.7.0) is LOAD ENGINE | KEYBINDS / STYLE | DEMOS /
IMPORT THEME | IMPORT LAYOUT. Each import button opens a file dialog,
copies the picked `.mr` / `.layout` file into `assets/themes` /
`assets/layouts` and applies it immediately.

**ES2D Turbo Designer (new in v1.6.0, v2 in v1.7.0):** a free offline web
page for building both file types visually (drag/resize/hide elements on a
1920x1080 canvas, multi-select, undo/redo, snap guides, per-element accent
colours, live theme colour preview, export `.layout` + preview `.png` +
theme `.mr`, import `.layout`):
https://maxshetrone.github.io/es2d-turbo-designer/ — source:
https://github.com/maxshetrone/es2d-turbo-designer.

**Drag strip v1.7.0 — personal-best ghost + braking test:** the timer
remembers your best 0-60 mph, 1/4 mile ET / trap speed and 60-0 mph braking
distance per engine (`<engine>_pb.txt` next to the engine script, loaded
with the engine). Each mark logs the delta to your best
(`0-60 MPH: 4.21 S  (PB 4.10, +0.11)` / `NEW PB (-0.08)`). Whenever the car
slows from above 60 mph to a standstill the **60-0 mph braking test** is
timed automatically (distance + time, logged and appended to
`<engine>_accel.txt` as a BRAKING TEST block); the test driver `[N8]`
triggers it after every quarter-mile run. The accel report ends with the
PB table.

**Dashboard extras (new in v1.4.0):** the right cluster has **EGT** (exhaust
gas temperature, °F) and **BACKPR.** (exhaust backpressure, psi) gauges
below the firing-order display; `[D]` brings the torque/power dyno graph to
the front of the oscilloscope and clears the previous pull; `[I]` sprays the
intercooler (heat soak → 0 in ~1 s).

## Full example — sequential twin-turbo + water-meth + E85

```mr
engine engine(
    name: "2JZ [I6] - Sequential Twin-Turbo + Water-Meth Demo",
    starter_torque: 200 * units.lb_ft,
    starter_speed: 500 * units.rpm,
    redline: 6000 * units.rpm,
    fuel: e85_fuel(),
    sequential_turbo: sequential_turbo(
        primary: turbocharger(
            enabled: true,
            max_boost: 0.45 * units.bar,
            spool_start_rpm: 1100 * units.rpm,
            spool_full_rpm: 2900 * units.rpm,
            spool_time: 0.55 * units.sec,
            decay_time: 0.80 * units.sec
        ),
        secondary: turbocharger(
            enabled: true,
            max_boost: 0.75 * units.bar,
            spool_start_rpm: 2600 * units.rpm,
            spool_full_rpm: 5200 * units.rpm,
            spool_time: 1.20 * units.sec,
            decay_time: 1.60 * units.sec,
            external_wastegate: true,
            boost_creep: 0.10,
            creep_start_rpm: 4800 * units.rpm,
            exhaust_backpressure: 0.6,
            surge_threshold: 0.18,
            surge_strength: 1.2
        ),
        transition_rpm: 4200 * units.rpm,
        transition_width: 1200 * units.rpm,
        pre_spool: 0.25
    ),
    water_meth: water_meth(
        enabled: true,
        start_boost: 0.45 * units.bar,
        full_boost: 0.85 * units.bar,
        cooling: 35.0,
        tank_capacity: 4.0 * units.L,
        spray_rate: 0.25 * units.L / units.minute
    ),
    hf_gain: 0.01,
    noise: 1.0,
    jitter: 0.23,
    simulation_frequency: 10000
)
```

The whole file is `assets/engines/turbo-mod-demos/10_bmw_m52_sequential.mr`.

## What's new in v2.1.1 — Piranha tutorial, guide sections, drag scroll

- `assets/script_editor_guide.md` is now a full coding tutorial (13 `#`
  sections): Piranha basics (nodes / inputs / outputs / alias / label /
  functions / units), the stock script walkthrough, how to add a turbo step
  by step, forced induction copy-paste blocks, value reference, common
  compile errors, editor controls.
- Guide header: `[<] SECTION NAME [>]` — arrows jump between the `#`
  sections, the name shows the current one.
- Drag inside the guide to scroll it fast (one line per 4 px).

## What's new in v2.1.0 — ENGINE BUILDER, script editor on the main menu

- CAREER MODE tuning is now the value-based **ENGINE BUILDER** (TUNE ENGINE in
  the career hub, `[Tab]`): ~24 values with `[-]` / `[+]`, where the right
  panel says what the value is and what higher / lower does. Boost values need
  their upgrade. Saved as `tune.<id>=<value>` in `career.txt`.
- The **SCRIPT EDITOR** is a main-menu button ("SCRIPT EDITOR"): a free
  sandbox editing `assets/sandbox/editor_car.mr`; its guide is the
  scrollable `assets/script_editor_guide.md`.
- Editor screen font: its own Silkscreen copy laid out with real glyph
  advances (compact), everywhere else the normal console font stays.
- Autocomplete preview (dimmed remainder after the caret) + `TAB: name (1/3)`
  status while cycling; the cursor is a thin caret.
- ENGINE VIEWER (screens 1 & 2): MAIN MENU button in the top-right corner.

## What's new in v2.0.1 — script editor polish

- The code area draws with a squeezed (80 %) character advance: letters sit
  closer together; cursor / click positions use the same width.
- Scrolling: the view only follows the cursor when the cursor moves, so the
  wheel / PageUp / PageDown scroll anywhere in the file.
- Text selection: mouse drag, Shift+click, Shift+arrows/Home/End/PageUp/
  PageDown, Ctrl+A; typing or Backspace/Delete replaces/deletes it;
  Ctrl+C / Ctrl+X / Ctrl+V (Windows clipboard).
- Tab completion: Tab completes the word before the cursor from your script
  words + the engine vocabulary (turbocharger, max_boost, spool_start_rpm,
  units.bar, ...); Tab again cycles the matches; no match = 4 spaces.

## What's new in v2.0.0 — main menu, career mode, in-game script editor

- **Main menu** at startup: CREATIVE MODE (free sandbox) or CAREER MODE.
- **Career mode**: stock Honda B18C5, $1500, the CAREER hub (`[Tab]`) with
  10 upgrades to buy and 8 events that pay credits (dyno 200/350/500 hp,
  0-60 in 6.0 s, 1/4 mile in 13.0 s, standing mile in 40 s, 0-300 km/h in
  30 s, 60-0 in 40 m). Saved in `career.txt` next to `settings.cfg`.
- **In-game script editor**: syntax highlighting, click-to-place cursor,
  typing (auto-indent, Tab = 4 spaces, repeat), `[APPLY & TEST]`,
  `[RESET]`, and a **GUIDE** panel (toggle) with ready-made snippets
  (TURBOCHARGER, SUPERCHARGER, TWIN-SCROLL, VGT, TWINCHARGED, SEQUENTIAL,
  COMPOUND, NITROUS, WATER-METH) that insert at the cursor.
- **Locked parts**: `[APPLY & TEST]` rejects parts you have not bought:
  `LOCKED PART: <NAME> - BUY IT IN THE CAREER GARAGE`.
- In career mode the DEMOS screen is off; `[Tab]` adds the CAREER hub and
  the editor; in the editor `[Esc]` goes back to the hub and the game
  hotkeys are suspended while typing.

## What's new in v1.8.0 — live tuning, audio page, engine spec, new demos

- **Live turbo pitch** — `[Z]` + wheel scales the turbo / supercharger whine
  (whistle + blade-pass tone) 0.50x–2.00x live (Space = 0.01 steps); saved as
  `turbo_pitch=`.
- **Live boost trim** — `[X]` + wheel scales every turbo's `max_boost`
  10%–120% (Space = 1% steps); saved as `boost_trim=`.
- **AUDIO page** (`[Tab]`) — volume, convolution, high-frequency gain,
  low/high-frequency noise and the simulation frequency as clickable rows
  (plus the leveler meter). **The old `[Z]`/`[X]`/`[C]`/`[V]`/`[B]`/`[N]` +
  wheel hotkeys are gone** — those keys are the new live-tuning controls.
- **ENGINE SPEC card** (`[Tab]`) — read-only spec sheet of the loaded engine.
- **Test driver tuning** — `[C]`/`[V]`/`[B]`/`[N]` + wheel: launch rpm, shift
  rpm, distance (1/4, 1/2 or 1 mile) and rolling start (off / 30–120 km/h);
  saved in `settings.cfg`.
- **Drag strip timer** also logs 0–300 km/h, the 1/2 mile and the standing
  mile (PBs: `zero_to_300`, `half_time`, `half_trap_kmh`, `mile_time`,
  `mile_trap_kmh`).
- **Blow-off valve gating** — `blow_off_volume` / `blow_off_sound` only play
  when `blow_off_valve` > 0 on the turbocharger; without a valve the lift-off
  gives the surge flutter instead (and a BOV car does not surge).
- **Demos rebuilt**: 16 demos on 16 different engines (05 Chevy 454
  twin-screw, 07 Audi I5 twincharged, 08 LFA V10 dynamics, 09 412 T2 thermal,
  10 BMW M52 sequential, 11 Audi I5 compound, 12 Hayabusa nitrous, 13 rally
  flat-4 AWD, 14 Honda B18 FWD, 15 H2R supercharged, 16 odd-fire V6 turbo).
- Fixed: engines with more than 8 cylinders crashed (Merlin V12 demo).

## What's new in v1.7.2 — lower turbo / supercharger pitch

- The turbo / supercharger whine is much lower: the whistle range defaults
  to `250`–`1500` Hz (was `450`–`3600`) and the blade-pass tone tops out at
  ~1.6 kHz (was ~4 kHz). Tune with `whistle_pitch_scale` or the
  `whistle_min_frequency` / `whistle_max_frequency` inputs.

## What's new in v1.7.1 — STYLE / DEMOS click fix

- Fixed: clicking a theme or layout card on the STYLE screen, or a demo row
  on the DEMOS screen, now applies the selection (the panels weren't hooked
  into the UI hover hit-test in v1.7.0). Clicking the KEYBINDS page also
  goes back now.
- Picking a theme or layout returns to the dash automatically, like loading
  a demo does.

## What's new in v1.7.0 — customization II: the STYLE screen

- **STYLE screen** — every theme and layout as a clickable card (themes
  with palette swatches, layouts with a PNG or schematic preview); replaces
  the removed `[F4]` / `[F5]` cycling keys. Hot-reloads the theme folder.
- **DEMOS screen** — demo engine browser (`assets/engines/turbo-mod-demos`),
  click a row to load it.
- **Layout PNG previews** — `<name>.png` next to `<name>.layout` shows up
  in its STYLE card (new textured-quad UI image renderer).
- **Per-element accent colours** — `color <id> 0xRRGGBB` in layout files
  (clusters hand their accent down to their gauges).
- **Personal-best ghost + 60-0 mph braking test** — `<engine>_pb.txt`
  remembers your bests, deltas on the dash, braking test appended to
  `<engine>_accel.txt`.
- **Drivetrain layouts** — `drivetrain_layout` on `vehicle(...)`: 0 RWD,
  1 FWD, 2 AWD; `weight_transfer_bias` default is now 0 = auto.
- **ES2D Turbo Designer v2** — multi-select, undo/redo, snap guides,
  accent colours, preview PNG export.
- Demos 13 (AWD launch) and 14 (FWD wheelspin).

## What's new in v1.6.0 — customization

- **Custom themes** — `[F4]` now cycles every theme in `assets/themes/*.mr`
  (stock six + your own `.mr` files, compiled on demand, named from the
  file name, saved by name in `settings.cfg`).
- **Per-element layouts** — `assets/layouts/*.layout` files join the `[F5]`
  cycle: `element <id> <x> <y> <w> <h>` moves/resizes any block or gauge,
  `hide <id>` hides it. 38 element ids, two example layouts shipped
  (`race_dash.layout`, `clean_dash.layout`).
- **IMPORT THEME / IMPORT LAYOUT buttons** — in the info panel next to LOAD
  ENGINE / KEYBINDS: pick a file, it is copied into `assets/themes` /
  `assets/layouts` and applied right away.
- **ES2D Turbo Designer** — offline visual editor for both file types:
  https://maxshetrone.github.io/es2d-turbo-designer/
- `settings.cfg` now lives next to the executable (file dialogs can change
  the working directory) and `theme=` / `layout=` are saved by name (old
  numeric values are still read).

## What's new in v1.5.0 — the street pack

- **Nitrous** — `nitrous(...)` node (`bottle_mass`, `flow_rate`, `cooling`);
  `[N6]` arms, hold `[N7]` sprays; NITROUS gauge, bottle drains, demo 12.
- **Drag strip timer** — 0-60 mph, 0-100 km/h, 1/4 mile (ET + trap) timed
  from a standstill, flashed on the dash, appended to `<engine>_accel.txt`.
- **Test driver `[N8]`** — automatic launch run (stage, clutch dump,
  auto-shift, brake to a stop).
- **Dyno ghost `[N9]`** — previous pull drawn behind the torque/power graph.
- **Weight transfer** — `weight_transfer_bias` / `center_of_mass` now shift
  the normal load under accel/braking (`bias + (h/L)·a/g`).

## What's new in v1.4.3

- **Recordings have audio** — the `[Insert]` video now carries the game's
  sound as an AAC track (mono 44.1 kHz, delayed by the audio buffer's lead
  so it stays in sync).
- **Windowed recording works** — odd window heights are padded by one black
  row (only an odd window width still blocks it).
- **Colors match the screen** — BT.709 RGB->YUV conversion + bt709/limited
  range tags (was BT.601, which shifted hues).

## What's new in v1.4.2

- **`[Insert]` video recording is real now** — the build ships the
  FFmpeg-based recorder (DTV=ON): `workspace\video_capture\engine_sim_video_capture_<date>_<time>.mp4`
  (H.264 1080p, real-time paced by wall clock, no audio), folder created
  automatically, path logged on the dash. Odd-sized windows can't record
  (H.264 needs even dimensions) — use fullscreen.

## What's new in v1.4.1

- **Traction control cuts sparks, not the throttle** — the throttle stays
  exactly where you put it (full throttle stays full), the torque cut is
  sized by the tire slip speed, and the launch stays at the traction limit.

## What's new in v1.4.0

- **Consequences pack** — `boost_limit` on `engine(...)` (overboost spark
  cut) and `octane` on `fuel(...)` (knock drops sparks); `[J]` toggles the
  whole pack off/on for tuning.
- **Wheelspin & traction control** — tire grip limits the driveline
  (`coeff_static_friction` / `coeff_dynamic_friction`), `traction_control`
  (0..1) on `vehicle(...)`, `[Left]` / `[Right]` adjust it live.
- **Themes & layouts** — `[F4]` cycles 6 themes, `[F5]` cycles 14 layouts
  (both saved).
- **Demo picker** — `[` / `]` cycle `assets/engines/turbo-mod-demos/`.
- **Dashboard extras** — EGT + backpressure gauges, intercooler sprayer
  `[I]`, dyno graph auto-focus on `[D]`.

## What's new in v1.3.2

- Fixed auto-shift jumping straight to the highest gear (the rpm was
  converted twice, so the upshift rpm always looked reached).

## What's new in v1.3.1

- **Settings persistence** — `settings.cfg` keeps the audio trims, sim
  frequency, auto-shift / cutout toggles and the loaded engine between runs.
- Missing saved engine → `SAVED ENGINE NOT FOUND: <path>`, no engine loaded.
- Shift light LED moved out of the "ENGINE SPEED" title into the dial corner.

## What's new in v1.3.0

- **Compressor map physics** — `compressor_surge_flow`, `compressor_choke_flow`,
  `ported_shroud` and the wheel size now limit real boost (choke caps the
  target and costs efficiency; left of the surge line the compressor surges
  and dumps the boost; a blow-off valve prevents the lift-off surge).
- **Compound turbos** — `compound_turbo(low_pressure: …, high_pressure: …)`:
  two turbos in series, pressure ratios multiply (demo 11).
- **Intercooler heat soak** — `intercooler_heat_soak`, `intercooler_water_air`;
  `intercooler_thermal_response` is now the soak time constant.
- **Auto-shift + shift light** — `transmission(...)`: `auto_shift`,
  `upshift_rpm`, `downshift_rpm`; `[P]` toggles live; tach frame warns near
  the redline.
- **Exhaust cutout** — `[O]`: louder, more direct, freer-flowing exhaust.
- **Keybinds screen** — KEYBINDS button on the dash / `[Tab]`.

## What's new in v1.2.0

- `sequential_turbo(...)` — sequential twin-turbo (primary + pre-spooled secondary, transition rpm & width).
- `turbocharger(...)`: `exhaust_backpressure`, `boost_creep`, `creep_start_rpm`, `external_wastegate`, `surge_threshold`, `surge_strength`.
- `water_meth(...)` — water-methanol injection (charge cooling + tank drain).
- `fuel(...)`: `charge_cooling`, plus the fuel presets `pump_gasoline_fuel()`, `race_gas_fuel()`, `e85_fuel()`, `methanol_fuel()`.
- Launch control tuning in-app: `[Page Up]` / `[Page Down]` adjust the 2-step rpm.
- External wastegate screamer sound; surge threshold / strength controls.







