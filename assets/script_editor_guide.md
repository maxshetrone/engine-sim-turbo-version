# HOW THIS GUIDE WORKS

Welcome to the script sandbox. This editor works on its own copy of the career car script (assets/sandbox/editor_car.mr). Everything is unlocked here: add parts, change values, press APPLY & TEST to compile and run it. Nothing you do here can break career mode.

- READ THIS GUIDE: wheel over the guide scrolls it, CLICK AND DRAG the guide to scroll fast, and the [<] [>] buttons at the top jump between sections.
- EDIT THE CODE: click to place the caret, drag or Shift+arrows to select, Ctrl+A / Ctrl+C / Ctrl+X / Ctrl+V, Tab completes the word you are typing (the match shows dimmed after the caret, Tab again cycles), Backspace / Delete / Enter / arrows / Home / End / PgUp / PgDn.
- APPLY & TEST saves the script, compiles it and loads the engine. If it does not compile, the previous script is put back. RESET restores the stock car. BACK or Esc goes to the main menu.

# THE PIRANHA LANGUAGE - THE BASICS

The engine simulator reads scripts written in a language called Piranha. It looks like C but it is a data-flow language: you describe objects (nodes) and plug them into each other.

- A NODE is a box that does something. You declare it like: name type(args...). Example: intake intake(plenum_volume: 1.3 * units.L, ...). The first word is the name you choose, the second is the type (from the library), the parentheses hold the inputs.
- INPUTS are the settings of a node, written key: value, separated by commas. Every input has a default, so you only write the ones you want to change. A missing comma is the most common error.
- Every input is just a value: a number, a number with a unit (2.5 * units.bar), true/false, a string ("roots"), or a function.
- OUTPUTS are what the node produces. Some outputs are always there (an intake gives you its output flow). You read an output with a dot: intake.output_flow.
- ALIAS makes an output visible under a name: alias output __out: engine; - this is how a node "returns" something. When you add a part to the engine you plug it in with engine.add_intake(...), engine.add_exhaust_system(...), engine.add_ignition_module(...) and so on.
- LABEL is a named constant: label bore(81 * units.mm). Everywhere else you can just write bore. Labels are evaluated in order - a label has to be declared before anything uses it.
- FUNCTIONS are curve tables: function exhaust_flow(50 * units.thou) exhaust_flow .add_flow_sample(0 * lift_scale, 0 * flow_attenuation) .add_flow_sample(...); - calling exhaust_flow(0.001) returns the interpolated value. The chained .add_... calls are method calls on the node.
- UNITS: always multiply by a unit: 5000 * units.rpm, 0.6 * units.bar, 4.0 * units.L. The units object is declared once at the top: units units(). Writing 3000 when you mean rpm changes the physics, not the syntax.
- COMMENTS: everything after // to the end of the line is ignored. Use them to remember what a line does.
- IMPORTS: import "engine_sim.mr" pulls in the node library (engine, intake, turbocharger...). The sandbox file is self-contained - the whole Honda engine is in one file.
- EVALUATION: the script is not executed top to bottom like a program - it builds a graph and the simulator solves it. Order of the top-level nodes does not matter, but labels must come before use and every node must be declared before it is referenced.

# THE ANATOMY OF THE STOCK SCRIPT

Scroll through the file - it is the stock Honda B18C5. Read it in this order:

- Lines 1-6: imports, the units and constants objects, and a label cycle (= 720 degrees, one full engine cycle).
- Then a few private nodes: wires (holds 4 ignition wires), the honda_vtec_head (cylinder head node: chamber volume, runner volumes, intake/exhaust flow curves as functions, then a generic_cylinder_head and camshafts inside it).
- public node honda_vtec_i4 { ... } is the engine itself: alias output __out: engine; then engine engine(...): name, starter_torque, starter_speed, redline, fuel(...), throttle_gamma, hf_gain, noise, jitter, simulation_frequency. THIS IS WHERE PARTS GET ADDED.
- Then the rotating assembly: label stroke / bore / rod_length / compression_height, crankshaft with add_rod_journal calls, piston_parameters, connecting_rod_parameters, cylinder_bank_parameters (bore + deck_height), a cylinder_bank with add_cylinder(piston: ..., connecting_rod: ...) per cylinder.
- Then the intake (...) and exhaust_system (...) blocks, the ignition_module with its timing curve and connect_wire calls, and the engine.add_... lines that glue the parts onto the engine.
- Below: private node integra_type_r (the vehicle: mass, drag, ratio, tire radius) and integra_type_r_transmission (gearbox: max_clutch_torque + add_gear ratios).
- Last: public node main { set_engine(honda_vtec_i4()) set_vehicle(integra_type_r()) set_transmission(integra_type_r_transmission()) } - tells the simulator what to run.

# HOW TO ADD A TURBO (STEP BY STEP)

A turbo is one extra input on the engine engine(...) block. Four steps:

- 1. Find the line redline: 8400 * units.rpm, inside engine engine(...).
- 2. Click at the end of that line and press Enter (auto-indent keeps the 8 spaces).
- 3. Type (or let Tab finish it): turbocharger: turbocharger(enabled: true, max_boost: 0.60 * units.bar, spool_start_rpm: 2000 * units.rpm, spool_full_rpm: 5500 * units.rpm),
- 4. APPLY & TEST. Done - boost builds, you hear the spool and the blow-off valve at lift off.

- The comma at the end matters: every entry in engine engine(...) ends with a comma except the last one (simulation_frequency: 20000 has none). Put your line right after redline - as long as the commas stay right.
- More power: raise max_boost (0.6 -> 1.0) or lower spool_start_rpm / spool_full_rpm for an earlier spool.
- twin_scroll: true sharpens the spool; variable_geometry: true (VGT) gives early boost without choking the top end. Add them inside turbocharger(...) after enabled: true.
- Spacing does not matter to Piranha - commas do. Keep the turbo on one line if that is easiest.

# OTHER FORCED INDUCTION - COPY THESE

Add these the same way as the turbo: one new line inside engine engine(...), right after redline.

- SUPERCHARGER: supercharger: supercharger(enabled: true, type: "roots", max_boost: 0.50 * units.bar, boost_start_rpm: 1000 * units.rpm, boost_full_rpm: 5000 * units.rpm),
- TWINCHARGED: twincharged: twincharged(supercharger: supercharger(enabled: true, type: "twin-screw", max_boost: 0.30 * units.bar, boost_start_rpm: 1000 * units.rpm, boost_full_rpm: 3800 * units.rpm, bypass_valve: 1.0, bypass_start_rpm: 3000 * units.rpm, bypass_full_rpm: 4400 * units.rpm), turbocharger: turbocharger(enabled: true, max_boost: 0.85 * units.bar, spool_start_rpm: 1900 * units.rpm, spool_full_rpm: 4600 * units.rpm)),
- SEQUENTIAL: sequential_turbo: sequential_turbo(primary: turbocharger(enabled: true, max_boost: 0.40 * units.bar, spool_start_rpm: 1100 * units.rpm, spool_full_rpm: 3200 * units.rpm), secondary: turbocharger(enabled: true, max_boost: 0.70 * units.bar, spool_start_rpm: 2800 * units.rpm, spool_full_rpm: 5800 * units.rpm), transition_rpm: 4600 * units.rpm),
- COMPOUND: compound_turbo: compound_turbo(low_pressure: turbocharger(enabled: true, max_boost: 0.45 * units.bar, spool_start_rpm: 1400 * units.rpm, spool_full_rpm: 4000 * units.rpm), high_pressure: turbocharger(enabled: true, max_boost: 0.50 * units.bar, spool_start_rpm: 2200 * units.rpm, spool_full_rpm: 6200 * units.rpm)),
- NITROUS: nitrous: nitrous(bottle_mass: 2.0 * units.kg, flow_rate: 0.02, cooling: 25.0),
- WATER-METH: water_meth: water_meth(enabled: true, start_boost: 0.40 * units.bar, full_boost: 0.80 * units.bar, cooling: 35.0, tank_capacity: 4.0 * units.L, spray_rate: 0.25 * units.L / units.minute),

- Sequential and compound take nested turbocharger(...) nodes: a turbo inside the parentheses of another node. Count your parentheses: one open, one close, per node.
- Mix and match: a turbocharger line AND a supercharger line together is allowed. Twincharged already contains both, so do not add a separate supercharger with it.

# VALUE REFERENCE - BOTTOM END

- BORE (mm): cylinder diameter. Higher = more displacement, torque and power everywhere, heavier parts, more friction. Lower = less power, less stress.
- STROKE (mm): piston travel (throw = stroke / 2). Higher = more displacement and low-end torque, piston speed caps the rpm. Lower = revs higher, less torque.
- ROD LENGTH (in): connecting rod. Higher = longer dwell at TDC, a bit more top end, gentler on the bore. Lower = punchier mid-range, more side load.
- COMPRESSION HEIGHT (in): pin to crown - with rod length and stroke it sets the deck height: stroke / 2 + rod_length + compression_height. Higher = raises the deck. Lower = more clearance.
- CHAMBER VOLUME (cc): the volume left at TDC - this is the compression ratio. Higher = LOWER compression (boost-safe, less off-boost power). Lower = HIGHER compression (more power, knock risk on boost).

# VALUE REFERENCE - HEAD, FUEL, INTAKE, EXHAUST

- REDLINE (rpm): the rated rpm. Higher = more power on tap (power = torque x rpm) if the engine breathes there. Lower = out of gear sooner.
- REV LIMIT (rpm): where the ignition cuts. Keep it just above the redline.
- MAX TURBULENCE EFFECT: burn speed. Higher = quicker, more complete burn - more power until it knocks. Lower = softer.
- MAX BURNING EFFICIENCY: the most fuel energy turned into power per cycle. Higher = more power for the same air. Lower = wasted heat.
- INTAKE FLOW RATE (k_carb): throttle body size. Higher = breathes easier, more top end. Lower = strangled top end.
- RUNNER LENGTH (in): Higher = torque peak lower in the range. Lower = torque peak higher up.
- PLENUM VOLUME (L): Higher = steadier pressure at high rpm. Lower = quicker response.
- HEADER PRIMARY (in): Higher = helps the low end. Lower = better top-end scavenging.
- EXHAUST FLOW RATE (k_carb): Higher = less backpressure, more power (especially on boost). Lower = backpressure kills top end.
- EXHAUST VOLUME (L): Higher = quieter, smoother flow. Lower = louder, more pulse energy.
- VELOCITY DECAY: how fast flow pulses die out: 0.5 in the intake, 1.0 in the exhaust (stock).

# VALUE REFERENCE - CAR, GEARBOX AND BOOST

- CAR MASS (lb): Higher = slower off the line, more traction. Lower = quicker everywhere.
- FINAL DRIVE (diff_ratio): Higher = harder acceleration, lower top speed. Lower = higher top speed, lazier.
- GEARS: the transmission .add_gear(2.105) lines - the gear ratios, first to last. Bigger first gear = harder launch.
- TURBO max_boost (bar): Higher = a lot more power - watch knock and the redline. No turbo line = none.
- spool_start_rpm / spool_full_rpm: where the turbo starts and reaches full boost. Higher = boost comes in later. Lower = earlier (watch for surge).
- compressor_efficiency / intercooler_efficiency (0..1): Higher = cooler, denser charge, more power.
- blow_off_valve: add blow_off_valve: 1.0, inside turbocharger(...) for the psshh at lift off. Without it a lifted turbo flutters (compressor surge).
- SUPERCHARGER max_boost (bar): instant boost, no lag. Higher = more power, more heat.
- NITROUS: a torque bump at full throttle while the bottle lasts, also cools the charge.
- WATER-METH: cools the charge on boost (start_boost / full_boost ramp the spray in).

# COMMON ERRORS AND HOW TO FIX THEM

- COMPILE FAILED: the last lines of error_log.log (next to the exe) say what Piranha did not like. The old script is restored - fix the line and APPLY again.
- Unknown identifier: you typed a name that is not declared yet. Check the spelling, and that the label / node is declared above its first use.
- Missing comma: every input inside node(...) must end with a comma except the last: max_boost: 0.6 * units.bar, spool_start_rpm: 2000 * units.rpm. A missing comma is almost always the problem when a valid-looking line fails.
- Wrong place: engine inputs (turbocharger:, nitrous:, ...) go INSIDE the engine engine(...) parentheses. A line pasted after the closing ) is a statement of its own and fails.
- Duplicate input: two turbocharger: lines (or max_boost twice) - remove one.
- Units: 2000 is not 2000 rpm - it is radians per second unless you write 2000 * units.rpm. Always multiply by the unit.
- Node order: a node must exist before another node references it (the intake before engine.add_intake(intake...)).
- A stray comma before ) or a missing parenthesis at the end of a nested turbo - count them: one ( and one ) per node.

# EDITOR CONTROLS

- Click: place the caret (the thin line). Drag, Shift+arrows, Shift+click or Ctrl+A: select. Ctrl+C / Ctrl+X / Ctrl+V: copy, cut, paste.
- Tab: complete the word before the caret (the preview shows dimmed after the caret; Tab again cycles the matches; the status line shows TAB: name (1/3)). No match = 4 spaces.
- Enter auto-indents to the same column. Backspace / Delete / arrows / Home / End / PgUp / PgDn all work.
- Wheel over the code scrolls the code. Wheel over this guide scrolls the guide. DRAG inside the guide scrolls it fast. [<] [>] at the top of the guide jump between sections.
- APPLY & TEST: save, compile, load. RESET: back to the stock car script. BACK or Esc: main menu.
