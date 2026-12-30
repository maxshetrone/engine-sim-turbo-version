# ENGINE SCRIPT GUIDE

This sandbox edits a copy of the career car script (assets/sandbox/editor_car.mr). Everything is unlocked here: add parts, change values, APPLY & TEST. Wheel = scroll this guide, wheel over the code = scroll the code.

## HOW A SCRIPT IS BUILT

- An engine is a node with an `engine engine(...)` block: name, starter torque, redline, fuel, throttle and the ignition timing live there. Parts are added as extra entries inside the parentheses, e.g. `turbocharger: turbocharger(...),`.
- `label` lines name values: `label bore(81 * units.mm)` - the rest of the script uses `bore` everywhere.
- Nodes are wired: `crankshaft`, `cylinder_bank`, `cylinder_head`, `intake`, `exhaust_system`, `ignition_module` are added to the engine at the end.
- `main` node picks the engine, vehicle and transmission.

## BOTTOM END

- BORE (mm): cylinder diameter. Higher = more displacement, torque and power everywhere, heavier parts, more friction. Lower = less power, less stress.
- STROKE (mm): piston travel (throw = stroke / 2). Higher = more displacement and low-end torque, but piston speed caps the rpm. Lower = revs higher, less torque.
- ROD LENGTH (in): connecting rod. Higher = longer dwell at TDC, a bit more top end, gentler on the bore. Lower = punchier mid-range, more side load.
- COMPRESSION HEIGHT (in): pin to crown. With rod length and stroke it sets the deck height. Higher = raises the deck. Lower = more clearance.
- CHAMBER VOLUME (cc): the volume left at TDC - this is the compression ratio. Higher = LOWER compression (boost-safe, less off-boost power). Lower = HIGHER compression (more power, knock risk on boost).

## HEAD AND FUEL

- REDLINE (rpm): the rated rpm. Higher = more power on tap (power = torque x rpm) if the engine breathes there. Lower = out of gear sooner.
- REV LIMIT (rpm): where the ignition cuts. Keep it just above the redline.
- MAX TURBULENCE EFFECT: burn speed. Higher = quicker, more complete burn - more power until it knocks. Lower = softer.
- MAX BURNING EFFICIENCY: the most fuel energy turned into power per cycle. Higher = more power for the same air. Lower = wasted heat.

## INTAKE AND EXHAUST

- INTAKE FLOW RATE (k_carb): throttle body size. Higher = breathes easier, more top end. Lower = strangled top end.
- RUNNER LENGTH (in): Higher = torque peak lower in the range. Lower = torque peak higher up.
- PLENUM VOLUME (L): Higher = steadier pressure at high rpm. Lower = quicker response.
- HEADER PRIMARY (in): Higher = helps the low end. Lower = better top-end scavenging.
- EXHAUST FLOW RATE (k_carb): Higher = less backpressure, more power (especially on boost). Lower = backpressure kills top end.
- EXHAUST VOLUME (L): Higher = quieter, smoother flow. Lower = louder, more pulse energy.
- VELOCITY DECAY: how fast flow pulses die out in the intake (0.5 stock).

## CAR AND GEARBOX

- CAR MASS (lb): Higher = slower off the line, more traction. Lower = quicker everywhere.
- FINAL DRIVE: differential ratio. Higher = harder acceleration, lower top speed. Lower = higher top speed, lazier.

## FORCED INDUCTION

- TURBOCHARGER: add `turbocharger: turbocharger(enabled: true, max_boost: 0.60 * units.bar, spool_start_rpm: 2000 * units.rpm, spool_full_rpm: 5500 * units.rpm),` inside engine engine(...).
- max_boost (bar): Higher = a lot more power - watch knock and the redline. Lower (0) = no turbo.
- spool_start_rpm: Higher = boost comes in later. Lower = boost earlier (watch for surge).
- spool_full_rpm: Higher = a longer, smoother spool. Lower = full boost arrives sooner.
- twin_scroll: true: sharper spool response. variable_geometry: true: VGT (boost builds early without choking the top end).
- SUPERCHARGER: `supercharger: supercharger(enabled: true, type: "roots", max_boost: 0.50 * units.bar, boost_start_rpm: 1000 * units.rpm, boost_full_rpm: 5000 * units.rpm),` - instant boost, no lag.
- TWINCHARGED: supercharger + turbocharger together, the supercharger bypasses at `bypass_full_rpm`.
- SEQUENTIAL TURBOS: small primary, big secondary, hand over at `transition_rpm`.
- COMPOUND TURBOS: low pressure + high pressure turbo compounding.
- NITROUS: `nitrous: nitrous(bottle_mass: 2.0 * units.kg, flow_rate: 0.02, cooling: 25.0),` - a torque bump while the bottle lasts.
- WATER-METH: `water_meth: water_meth(enabled: true, start_boost: 0.40 * units.bar, full_boost: 0.80 * units.bar, cooling: 35.0, tank_capacity: 4.0 * units.L, spray_rate: 0.25 * units.L / units.minute),` - cools the charge on boost.

## EDITOR CONTROLS

- Click: place the cursor. Drag or Shift + arrows: select. Ctrl+A: select all. Ctrl+C / X / V: copy, cut, paste.
- Tab: complete the word before the cursor (Tab again cycles matches). Backspace / Delete / Enter / arrows / Home / End / PgUp / PgDn.
- APPLY & TEST: saves the script, compiles and loads the engine. A compile error restores the previous script.
- RESET: back to the stock car script. BACK or Esc: main menu.
