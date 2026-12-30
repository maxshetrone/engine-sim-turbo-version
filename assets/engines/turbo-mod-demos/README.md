# Turbo & Supercharger Mod Demos

Demo engines showcasing the custom forced-induction types. Every demo is a
different engine (16 demos, 16 engines - no two share a base), so there is
some variety while you compare how the types behave (watch the boost gauge
and listen to the spool-up / whine).

The whole set was rebuilt by hand for v1.8.0: the old duplicates (five 2JZ
demos, five 60° V6 demos) were replaced with distinct engines.

| File | Engine | Type | Script input |
|---|---|---|---|
| `01_ej25_single_scroll.mr` | Subaru EJ25 flat-4 | Single-scroll turbo (baseline), blow-off valve | — |
| `02_2jz_twin_scroll.mr` | 2JZ inline-6 | Twin-scroll turbo — earlier onset, 30% faster spool, blow-off valve | `twin_scroll: true` |
| `03_ferrari_f136_vgt.mr` | Ferrari F136 V8 | VGT turbo — earliest onset, fastest spool, stronger part-throttle boost, blow-off valve | `variable_geometry: true` |
| `04_gm_ls_roots.mr` | GM LS V8 | Roots supercharger — belt-driven, instant linear boost | `supercharger: supercharger(type: "roots", ...)` |
| `05_chevy_454_twin_screw.mr` | Chevrolet 454 V8 | Twin-screw supercharger — instant linear boost, better efficiency, on a big-block pickup | `supercharger: supercharger(type: "twin-screw", ...)` |
| `06_merlin_centrifugal.mr` | Merlin V12 | Centrifugal supercharger — instant boost that grows with rpm² | `supercharger: supercharger(type: "centrifugal", ...)` |
| `07_audi_i5_twincharged.mr` | Audi 2.3 inline-5 | Twincharged — belt blower + turbo in series, blower bypass valve, electronic boost control, flex clutch | `twincharged: twincharged(supercharger: ..., turbocharger: ...)` |
| `08_lfa_v10_dynamics.mr` | Lexus LFA V10 | Vehicle dynamics — driveline flex, brakes, tire grip inputs (turbo 0.45 bar; wheelspin; `traction_control` optional) | `vehicle(simulate_flex: true, stiffness: 40, ...)` |
| `09_ferrari_412_thermal.mr` | Ferrari 412 T2 V12 | Thermal & exhaust — hot block / wall heat transfer, convolution mix, exhaust backflow mixing (turbo 0.35 bar) | `engine(block_temperature: celcius(110), heat_transfer_coefficient: 220, convolution: 0.5, ...)` |
| `10_bmw_m52_sequential.mr` | BMW M52B28 inline-6 | Sequential twin-turbo (primary + pre-spooled secondary, transition rpm), water-methanol injection, E85 fuel, external wastegate screamer, boost creep, exhaust backpressure, surge tuning | `sequential_turbo: sequential_turbo(...)`, `water_meth: water_meth(...)`, `fuel: e85_fuel()` |
| `11_audi_i5_compound.mr` | Audi 2.2 inline-5 | Compound turbos — low-pressure + high-pressure turbo in series (pressure ratios multiply), water-air intercooler, external wastegate, blow-off valve | `compound_turbo: compound_turbo(...)`, `intercooler_water_air: true` |
| `12_hayabusa_nitrous.mr` | Suzuki Hayabusa I4 | Turbo (0.45 bar) + **nitrous** (`nitrous(...)`) — `[N6]` arm, hold `[N7]` spray; try it with `[N8]` test driver | nitrous |
| `13_rally_flat4_awd_launch.mr` | Rally Flat-4 Turbo (Impreza WRC99) | **AWD launch** — `drivetrain_layout: 2`: every wheel is driven, the whole weight grips (load factor 1), no wheelspin; VGT turbo 2.07 bar; try `[N8]` for a launch + braking run with the personal-best ghost | `vehicle(drivetrain_layout: 2, ...)` |
| `14_honda_b18_fwd_wheelspin.mr` | Honda B18C5 VTEC I4 | **FWD wheelspin** — `drivetrain_layout: 1`: the front axle drives and acceleration unloads it (bias 0.62 auto) — spins the tires on a hard launch; turbo 0.60 bar; dial in `traction_control` with `[Left]` / `[Right]` | `vehicle(drivetrain_layout: 1, ...)` |
| `15_kawasaki_h2r_supercharged.mr` | Kawasaki Ninja H2R I4 | Showcase: the factory supercharged sportbike (0.55 bar) | `supercharger: supercharger(...)` |
| `16_odd_fire_v6_turbo.mr` | Odd-fire 90° V6 | Showcase: odd-fire V6 with a single turbo (0.70 bar) — **no blow-off valve**: lifting off at boost makes the compressor surge/flutter | `turbocharger: turbocharger(...)` |

**Blow-off valve gating (v1.8.0):** the blow-off "psshh" only plays when a
blow-off valve is fitted (`blow_off_valve > 0` on the turbocharger). A turbo
without one surges instead ("stutututu"), and a BOV car does not surge.
Demos 01-03, 08, 09, 11-14 carry a valve; 10 and 16 flutter (and the
supercharger demos have no blow-off at all).

Superchargers are belt-driven: no spool lag (boost follows rpm instantly).
Roots / twin-screw build boost roughly linearly with rpm, the centrifugal
with rpm squared. They have their own `supercharger(...)` block (with
`type`, `boost_start_rpm` / `boost_full_rpm`, `compressor_efficiency`,
`intercooler_efficiency`, whistle/audio controls, ...) and each type has
its own on-screen graphic (lobed rotors / three-lobe rotors / volute
impeller).

Placing and sizing works exactly like turbochargers: `position_x` /
`position_y` move the graphic (offsets from the crank center, e.g. in
`units.inch`; both zero = automatic spot) and `visual_scale` resizes it
(1.0 = default, clamped 0.25-4.0).

Because the blower is spun off the crank, it costs engine power (belt drag).
The drive torque is estimated from the airflow and the compression work, so
the dyno loses power at high rpm: a roots blower (lower efficiency) costs
more than a twin-screw for the same boost, and the centrifugal's cost grows
with rpm cubed as its boost climbs. Scale it with `drive_loss` on the
supercharger block (1.0 = realistic, 0.0 = the blower freewheels and costs
nothing, higher = exaggerate the drag).

Using both `turbocharger(...)` and `supercharger(...)` on the same engine is
still an error - combine them with the `twincharged(...)` block instead:

```text
engine engine(
    name: "Twincharged V6",
    twincharged: twincharged(
        supercharger: supercharger(type: "twin-screw", max_boost: 0.35 * units.bar, ...),
        turbocharger: turbocharger(max_boost: 0.9 * units.bar, ...)
    ),
    ...
)
```

Twincharging compounds the two stages in series (the belt blower feeds the
turbo), so the pressure ratios multiply instead of the boosts adding. The
engine builds the supercharger as stage 0 and the turbocharger as stage 1.

**Supercharger bypass valve** (`bypass_valve`, `bypass_start_rpm`,
`bypass_full_rpm` on `supercharger(...)`): opens between the two rpm points
(up to `bypass_valve`, 0 = no valve). An open bypass routes the air around
the rotor pack - boost, belt drag and the blower whine all fade out - which is
what lets the turbo take over the top end of a twincharged engine. The 07
demo (Audi I5 twincharged) opens it between 3000 and 4400 rpm on a
twin-screw blower.

**Electronic boost control** (`boost_controller: true`,
`boost_controller_gain`, `boost_gear_1` ... `boost_gear_6` on
`turbocharger(...)`): a solenoid holds the wastegate shut harder for a
faster spool (gain), and scales the boost target per gear (e.g. 0.55 in 1st,
0.8 in 2nd) for traction. The response time (`boost_controller_response`,
default 0.08 s) slews the trim on gear changes.

**Clutch flex model** (`simulate_flex: true`, `max_clutch_flex`,
`limit_clutch_flex`, `clutch_stiffness`, `clutch_damping` on
`transmission(...)`): the clutch becomes a torsional spring-damper between
the crank and the driveline instead of a rigid link - launch slip, driveline
wind-up and a softer clutch feel; the disc locks once the twist hits
`max_clutch_flex` (with `limit_clutch_flex: true`). The 07 demo uses it.

**Vehicle dynamics pack** (all on `vehicle(...)`):

- **Drivetrain flex** - `simulate_flex: true`, covered by `stiffness`
  (lb_ft/deg), `damping`, `max_flex` (deg) and `limit_flex`. Same idea as the
  flex clutch, but on the vehicle side: the driveline is connected to the car
  through a torsional spring-damper instead of a rigid link, so launches wind
  the driveline up against the car. The 08 demo runs 40 lb_ft/deg, 2.0 deg cap.
- **Tire grip** - `coeff_static_friction` and `coeff_dynamic_friction` now
  limit the driveline's coupling torque (mu x m g x the effective radius of
  the car through the current gear): push harder than the static grip and
  the tires spin on the dynamic grip (wheelspin, v1.4.0). `traction_control`
  (0..1) is the traction control strength: while the tires spin the
  simulator cuts engine torque by dropping that fraction of the sparks
  (0.5 = half, 1.0 = full) - the throttle plate is not touched, full
  throttle stays full throttle (v1.4.1). Adjust live with `[Left]` /
  `[Right]`.
  `wheel_base`, `track`, `center_of_mass`, `weight_transfer_bias` are
  — since v1.5.0 the normal load includes longitudinal weight transfer:
  `N/(mg) = weight_transfer_bias + (center_of_mass / wheel_base) * a/g`
  (`weight_transfer_bias` = share of the weight on the driven axle at rest,
  default 1.0; `center_of_mass` = CG height); `track` is accepted for
  compatibility.
- **Brakes** - `max_brake_force` (N) and `max_brake_torque` (lb_ft). Hold
  `[.]` in the app to brake; the braking force is the smaller of the force cap
  and the torque cap converted through the tire radius.

**Engine thermal model** (`engine(...)`): `heat_transfer_coefficient`
(W/m²/K, default 100) scales the heat the combustion chamber loses to its
walls, and `block_temperature` sets the wall temperature (default
`celcius(90)`; the script helper `celcius(x)` converts °C to K). A hot block
loses less heat and makes more power; a higher coefficient loses more.

**Sound & exhaust depth**:

- `convolution` (`engine(...)`, default 1.0, 0-4): scale of the exhaust
  impulse-response convolution - 1.0 is the stock mix, lower is drier/more
  direct, higher is more reverberant. The AUDIO page (`[Tab]`) trims it live.
- `backflow_atmospheric_mixing` (`exhaust_system_parameters(...)` /
  `exhaust_system(...)`, 0-1, default 0): when the exhaust pressure drops
  below atmospheric and gas is drawn back in through the tailpipe, this sets
  how much of that is fresh air with oxygen (0 = inert gas only, 1 = air).
  Oxygen in the exhaust enables afterfire/burble behaviour.

**v1.5.0 — the street pack (nitrous, drag timer, test driver, dyno ghost, weight transfer):**

- **Nitrous** — `nitrous(...)` on `engine(...)`: `bottle_mass` (4.5 kg),
  `flow_rate` (0.045 kg/s ≈ a 100 shot) and `cooling` (30 K). `[N6]` arms
  the bottle, hold `[N7]` to spray: the wet N2O shot adds an oxygen-rich
  charge (a ~+44 Nm shot on the Hayabusa demo) and cools the intake; the
  bottle drains and the dash shows a NITROUS gauge. Demo 12
  (`12_hayabusa_nitrous.mr`, 1.8 kg bottle).
- **Drag strip timer** — from a standstill the dash times 0-60 mph,
  0-100 km/h and the 1/4 mile (ET + trap speed); the run is written to
  `<engine>_accel.txt` next to the engine script.
- **Test driver `[N8]`** — automatic acceleration run: stage in 1st at 55%
  redline, dump the clutch, auto-shift, brake after the 1/4 mile. Since
  v1.8.0 it is tunable: `[C]` + wheel launch rpm, `[V]` + wheel shift rpm,
  `[B]` + wheel distance (1/4 mile, 1/2 mile, 1 mile) and `[N]` + wheel
  rolling start (off / 30 / 60 / 90 / 120 km/h).
- **Dyno ghost `[N9]`** — the previous pull stays behind the torque/power
  dyno graph for comparison.
- **Weight transfer** — `weight_transfer_bias` (driven-axle weight share)
  and `center_of_mass` (CG height) move the normal load under accel/braking.

**v1.4.0 — consequences pack, wheelspin + TC, themes & layouts, demo picker:**

- **Consequences pack** (toggle with `[J]`):
  - `boost_limit` on `engine(...)` — overboost protection: above the limit
    (Pa above ambient) the ECU cuts spark until the boost falls back below
    90% of it. 0 = off.
  - `octane` on `fuel(...)` — knock model: knock starts when
    `(pressure ratio - 1) x (charge temp / 298 K)^2` exceeds
    `0.0137 x octane`; a knocking engine drops up to 85% of its sparks.
    0 = off for that fuel (the fuel presets set 91 / 100 / 105 / 120).
  - `[J]` turns the whole pack off/on for tuning.
- **Wheelspin & traction control** — tires have a grip limit now
  (`coeff_static_friction` / `coeff_dynamic_friction`), `traction_control`
  (0..1) on `vehicle(...)`, `[Left]` / `[Right]` adjust it live.
- **Themes & layouts** — `[F4]` cycles the six color themes; `[F5]` cycles
  14 dash layouts.
- **Demo picker** — `[` / `]` loads the previous / next demo engine.
- **Dashboard extras** — EGT + backpressure gauges (right cluster),
  intercooler sprayer `[I]`, dyno graph auto-focus on `[D]`.

**v1.3.0 — compressor map, compound turbos, heat soak, auto-shift, cutout:**

- **Compressor map (physics)**: `compressor_surge_flow`, `compressor_choke_flow`,
  `ported_shroud` and the wheel size now limit the real boost: too much flow
  for the wheel (= more than `compressor_choke_flow` of its rated flow, which
  scales with `compressor_inducer`² and `max_shaft_speed`) chokes it (boost
  capped, efficiency drops), and flow left of the surge line makes it surge
  and dump the boost. A blow-off valve (`blow_off_valve` > 0) prevents the
  lift-off surge.
- **Compound turbos**: `compound_turbo: compound_turbo(low_pressure: …,
  high_pressure: …)` on the engine — two turbos in series, pressure ratios
  multiply (like twincharging with two turbos). Demo 11.
- **Intercooler heat soak**: `intercooler_heat_soak` (0..1, default 0.35),
  `intercooler_thermal_response` (soak time) and `intercooler_water_air`
  (slower soak, slower recovery).
- **Auto-shift**: `transmission(...)` inputs `auto_shift`, `upshift_rpm`,
  `downshift_rpm` (0 = 96% redline / ~53% of that). `[P]` toggles it live.
  Shift light: the tach frame turns orange at 94% of the redline, flashes
  red at 98.5%.
- **Exhaust cutout**: `[O]` in the app — louder (+80%), more direct exhaust
  (less reverb) and more free-flowing at the outlet.
- **Keybinds screen**: KEYBINDS button on the dash (or `[Tab]`).

**v1.2.0 — sequential twin-turbo, water-meth, fuels, creep:**

- `sequential_turbo(...)` (`engine(...)` input): `primary` + `secondary`
  turbos, `transition_rpm` / `transition_width` (hand-off), `pre_spool`
  (how ready the secondary is kept). Each stage is a normal `turbocharger(...)`.
- `turbocharger(...)`: `exhaust_backpressure` (0 = free exhaust, 1 = realistic,
  costs boost at high rpm), `boost_creep` + `creep_start_rpm` (boost climbs
  above `max_boost` when the wastegate runs out of flow), `external_wastegate`
  (screamer pipe: loud sharp wastegate sound, halves creep), `surge_threshold`
  and `surge_strength` (surge/flutter tuning).
- `water_meth(...)` (`engine(...)` input): `start_boost`, `full_boost`,
  `cooling` (K of charge cooling at full flow), `tank_capacity`, `spray_rate`.
  Cools the charge above the boost threshold and drains the tank.
- Fuels: `fuel(...)` gained `charge_cooling`; presets in
  `es/part-library/parts/fuels.mr`: `pump_gasoline_fuel()`, `race_gas_fuel()`,
  `e85_fuel()`, `methanol_fuel()` — use as `fuel: e85_fuel()`.
- Launch control: `[Page Up]` / `[Page Down]` adjust the 2-step rpm live
  (100 rpm steps, `[Shift]` = 500).

The 10 demo shows all of these on the BMW M52 inline-6. The 08 demo (Lexus
LFA V10) shows the vehicle pack and the 09 demo (Ferrari 412 T2 V12) the
thermal/audio inputs.

Load one with the LOAD ENGINE button, or point `main.mr` at it.

Convention: a new demo engine (on a new base engine) is added to this folder
whenever a new turbocharger or supercharger type is added (`07_...`, `08_...`).


