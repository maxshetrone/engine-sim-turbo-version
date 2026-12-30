#include "../include/turbocharger.h"

#include "../include/constants.h"

#include <algorithm>
#include <cmath>

Turbocharger::Turbocharger() {
    m_spool = 0.0;
    m_boost = 0.0;
    m_shaftSpeed = 0.0;
    m_shaftAngle = 0.0;
    m_driveTorque = 0.0;
    m_engineDisplacement = 0.0;
    m_bypass = 0.0;
    m_gearTrim = 1.0;
    m_antiLagActive = false;
    m_creep = 0.0;
    m_turbinePressure = 0.0;
    m_compressorFlow = 0.0;
    m_efficiencyScale = 1.0;
    m_intercoolerSoak = 0.0;
    m_surging = false;
}

Turbocharger::~Turbocharger() {
    /* void */
}

void Turbocharger::initialize(const Parameters &params) {
    m_parameters = params;

    m_spool = 0.0;
    m_boost = 0.0;
    m_shaftSpeed = 0.0;
    m_shaftAngle = 0.0;
    m_driveTorque = 0.0;
    m_engineDisplacement = 0.0;
    m_bypass = 0.0;
    m_gearTrim = 1.0;
    m_antiLagActive = false;
    m_creep = 0.0;
    m_turbinePressure = 0.0;
    m_compressorFlow = 0.0;
    m_efficiencyScale = 1.0;
    m_intercoolerSoak = 0.0;
    m_surging = false;
}

void Turbocharger::update(double dt, double engineRpm, double throttle, int gear) {
    // Live boost trim (v1.8.0): the app's boost trim dial scales max_boost.
    const double maxBoost = m_parameters.maxBoost * m_boostTrim;

    // Turbocharger type modifiers:
    //  - twin-scroll: two separate exhaust scrolls (paired cylinders) keep
    //    the exhaust pulses separated, so the turbine comes on boost earlier
    //    and spools faster than a single-scroll turbo.
    //  - variable geometry (VGT): vanes close at low exhaust flow (small
    //    A/R) for the earliest onset and fastest spool, and open at high
    //    flow so the turbine does not choke the top end. Closed vanes also
    //    hold more boost at part throttle.
    double onsetScale = 1.0;      // applied to spool_start_rpm
    double spoolTimeScale = 1.0;  // applied to spool_time
    double throttleFloor = 0.25;  // part-throttle boost floor

    if (m_parameters.variableGeometry) {
        onsetScale = 0.75;
        spoolTimeScale = 0.50;
        throttleFloor = 0.40;
    }
    else if (m_parameters.twinScroll) {
        onsetScale = 0.85;
        spoolTimeScale = 0.70;
    }

    // Geometry modifiers (all neutral at the default wheel sizes / A/R):
    //  - bigger turbine wheels  -> more inertia and later onset
    //  - smaller turbine A/R    -> earlier and quicker spool
    //  - bigger compressor wheel -> more inertia
    //  - the turbine exducer + A/R and the compressor inducer set the flow
    //    capacity; a small turbine chokes the top end (caps the boost target)
    const double arRatio = std::fmin(3.0, std::fmax(0.3,
        m_parameters.turbineAr / 0.82));
    const double turbineDiameter = std::fmin(3.0, std::fmax(0.3, std::sqrt(
        std::fmax(0.05, m_parameters.turbineInducer / 50.0)
        * std::fmax(0.05, m_parameters.turbineExducer / 45.0))));
    const double compressorDiameter = std::fmin(3.0, std::fmax(0.3, std::sqrt(
        std::fmax(0.05, m_parameters.compressorInducer / 45.0)
        * std::fmax(0.05, m_parameters.compressorExducer / 58.0))));

    onsetScale *= std::pow(turbineDiameter, 0.70) * std::pow(arRatio, 0.50);
    spoolTimeScale *= std::pow(turbineDiameter, 2.0)
        * std::pow(arRatio, 0.75) * compressorDiameter;

    const double capacity = std::fmin(1.0, std::fmin(
        std::pow(std::fmax(0.05, m_parameters.turbineExducer / 45.0), 2.0) * arRatio,
        std::pow(std::fmax(0.05, m_parameters.compressorInducer / 45.0), 2.0)));

    // Electronic boost control: the per-gear boost trim (slewed with the
    // actuator response time so gear changes do not step the boost).
    double gearTrimTarget = 1.0;
    if (m_parameters.boostController && gear >= 1) {
        const int gearIndex = std::min(gear, 6) - 1;
        gearTrimTarget =
            std::min(2.0, std::max(0.0, m_parameters.boostGear[gearIndex]));
    }
    {
        const double tau = std::fmax(0.0, m_parameters.boostControllerResponse);
        const double alpha = (tau > 1E-6) ? dt / (tau + dt) : 1.0;
        m_gearTrim += (gearTrimTarget - m_gearTrim) * alpha;
    }

    double target = 0.0;
    bool instantSpool = false;
    double shaftDrive = 0.0; // supercharger: shaft speed follows engine rpm
    double bypass = 0.0;     // supercharger bypass valve opening (0..1)
    if (m_parameters.enabled) {
        const double startRpm =
            units::toRpm(m_parameters.spoolStartRpm) * onsetScale;
        const double fullRpm = units::toRpm(m_parameters.spoolFullRpm);

        if (m_parameters.superchargerType > 0) {
            // Belt-driven supercharger: the blower is spun by the crank, so
            // boost follows the engine rpm directly with no spool lag. Roots
            // and twin-screw blowers build boost roughly linearly with rpm;
            // the centrifugal builds it with the square of rpm.
            if (fullRpm > startRpm) {
                shaftDrive = std::min(1.0, engineRpm / fullRpm);
            }
            if (fullRpm > startRpm && engineRpm > startRpm) {
                double ramp = (engineRpm - startRpm) / (fullRpm - startRpm);
                ramp = std::min(1.0, std::max(0.0, ramp));
                if (m_parameters.superchargerType == 3) ramp *= ramp;

                target = std::min(ramp, capacity);
                target *= throttleFloor
                    + (1.0 - throttleFloor) * std::min(1.0, std::max(0.0, throttle));
                instantSpool = true;
            }

            // Bypass valve: opens over bypassStartRpm..bypassFullRpm (up to
            // bypassValve). Once open the air goes around the rotor pack, so
            // the blower stops making boost and stops dragging the belt.
            if (m_parameters.bypassValve > 0.0) {
                const double bypassStart = units::toRpm(m_parameters.bypassStartRpm);
                const double bypassFull = units::toRpm(m_parameters.bypassFullRpm);
                if (bypassFull > bypassStart && engineRpm > bypassStart) {
                    double r = (engineRpm - bypassStart) / (bypassFull - bypassStart);
                    r = std::min(1.0, std::max(0.0, r));
                    bypass = std::min(1.0,
                        r * std::min(1.0, std::max(0.0, m_parameters.bypassValve)));
                }
            }
            target *= (1.0 - bypass);
            shaftDrive *= (1.0 - bypass);
        }
        else if (engineRpm > startRpm && fullRpm > startRpm && throttle > 0.05) {
            target = (engineRpm - startRpm) / (fullRpm - startRpm);
            target = std::min(1.0, std::max(0.0, target));

            // Sequential staging: the secondary stage (role 2) is kept
            // pre-spooled so that it is ready when the gate opens at the
            // transition rpm; the primary (role 1) starts phasing down at
            // the transition so the hand-off feels like a real sequential.
            if (m_parameters.sequentialRole == 2) {
                const double transition =
                    units::toRpm(m_parameters.sequentialTransitionRpm);
                if (engineRpm > 0.5 * transition) {
                    const double pre = std::fmin(1.0,
                        std::fmax(0.0, m_parameters.sequentialPreSpool));
                    target = std::max(target, pre);
                }
            }
            else if (m_parameters.sequentialRole == 1) {
                const double transition =
                    units::toRpm(m_parameters.sequentialTransitionRpm);
                const double width = std::fmax(1.0,
                    units::toRpm(m_parameters.sequentialTransitionWidth));
                double r = (engineRpm - transition) / width;
                r = std::fmin(1.0, std::fmax(0.0, r));
                const double gate = r * r * (3.0 - 2.0 * r);
                target *= (1.0 - 0.5 * gate);
            }

            // Top-end flow limit: a small turbine / compressor cannot
            // support full boost, so the rpm ramp tops out at `capacity`.
            target = std::min(target, capacity);

            // Boost can only build while the throttle is open
            target *= throttleFloor
                + (1.0 - throttleFloor) * std::min(1.0, std::max(0.0, throttle));

            // Electronic boost control: per-gear boost target trim.
            if (m_parameters.boostController) {
                target *= m_gearTrim;
            }
        }
    }
    m_bypass = bypass;

    // ---- Compressor map: corrected flow, choke and surge ------------------
    // The compressor is a wheel of a given size: its flow capacity scales
    // with the inducer area and the tip speed at max_shaft_speed. The engine's
    // (corrected) air flow is expressed as a fraction of that capacity:
    //   flow = corrected volume flow / rated flow
    //  - flow above compressor_choke_flow: the wheel is choked - the map line
    //    goes vertical, the boost target can no longer be held and the
    //    efficiency (charge heat) drops.
    //  - flow left of the surge line: too much pressure ratio for too little
    //    flow (throttle snapped shut at boost, or a turbo far too big for the
    //    engine): the compressor surges and the boost collapses.
    // A ported shroud widens the map to the left (lower surge flow) and a
    // blow-off valve vents the charge on lift-off, so a car with a BOV does
    // not surge when the throttle closes.
    double flowQ = 0.0;
    double chokeScale = 1.0;
    double efficiencyScale = 1.0;
    bool surging = false;
    const bool isTurbo = (m_parameters.superchargerType == 0);
    if (m_parameters.enabled && isTurbo
        && m_engineDisplacement > 0.0 && engineRpm > 1.0)
    {
        const double inducer = std::fmin(0.5,
            std::fmax(0.005, m_parameters.compressorInducer * 1.0e-3));
        const double tipSpeed = m_parameters.maxShaftSpeed * (0.5 * inducer);
        const double inducerArea = 0.25 * constants::pi * inducer * inducer;
        const double ratedFlow = 0.9 * inducerArea * tipSpeed;

        const double chargePressure = getCompressorPressure();
        const double pressureRatio = std::fmax(
            1.0, chargePressure / m_parameters.ambientPressure);
        const double chargeTemperature = getCompressorTemperature();
        const double volumeFlow = m_engineDisplacement * (engineRpm / 120.0);
        const double throttleFlow =
            0.15 + 0.85 * std::fmin(1.0, std::fmax(0.0, throttle));

        flowQ = volumeFlow * throttleFlow
            * (chargePressure / m_parameters.ambientPressure)
            * (m_parameters.ambientTemperature
                / std::fmax(50.0, chargeTemperature))
            / std::fmax(1.0e-6, ratedFlow);

        const double choke = std::fmax(0.2, m_parameters.compressorChokeFlow);
        if (flowQ > choke) {
            chokeScale = std::fmax(0.25, choke / flowQ);
            efficiencyScale *= 1.0
                - 0.4 * std::fmin(1.0, (flowQ - choke) / choke);
        }

        const double shroud =
            std::fmin(1.0, std::fmax(0.0, m_parameters.portedShroud));
        const double surgeFlow =
            std::fmax(0.01, m_parameters.compressorSurgeFlow)
            * (1.0 - 0.5 * shroud);
        const double surgeLine =
            surgeFlow * (1.0 + 0.8 * (pressureRatio - 1.0));

        const bool bovOpen =
            (m_parameters.blowOffValve > 0.0 && throttle < 0.2);

        // Some margin left of the surge line before the compressor actually
        // breaks into surge, so the operating point can sit near it stably.
        surging = (pressureRatio > 1.25 && m_spool > 0.2 && !bovOpen
            && flowQ < 0.55 * surgeLine);
        if (surging) {
            efficiencyScale *= 0.85;
        }
    }
    m_compressorFlow = flowQ;
    m_efficiencyScale = efficiencyScale;
    m_surging = surging;

    if (chokeScale < 1.0) {
        target *= chokeScale;
    }

    // Electronic boost control: the solenoid holds the wastegate shut harder
    // while spooling, so boost builds faster than with the mechanical spring.
    if (m_parameters.boostController) {
        const double gain = std::min(10.0, std::max(0.0, m_parameters.boostControllerGain));
        spoolTimeScale *= 1.0 / (1.0 + 2.0 * gain);
    }

    if (instantSpool) {
        m_spool = target;
    }
    else {
        // Anti-lag ([K] toggle): hold the spool when off throttle.
        const double decayScale = m_antiLagActive ? 25.0 : 1.0;
        const double tau = (target > m_spool)
            ? m_parameters.spoolTime * spoolTimeScale
            : m_parameters.decayTime * decayScale;
        const double alpha = (tau > 1E-6)
            ? dt / (tau + dt)
            : 1.0;

        m_spool += (target - m_spool) * alpha;
        m_spool = std::min(1.0, std::max(0.0, m_spool));
    }

    if (m_surging) {
        // Compressor surge: the boost breaks down - the spool is dumped in
        // fast pulses until the pressure ratio falls back under the surge
        // line (then the normal spool model takes over again).
        m_spool += (0.0 - m_spool) * (dt / (0.06 + dt));
    }

    // ---- Intercooler heat soak -------------------------------------------
    // The core heats up under sustained boost and loses up to
    // intercoolerHeatSoak of its effectiveness, recovering off boost over
    // the slower cool-down side. Water-air cores have much more thermal mass.
    // With the sprayer on ([I]), water on the core cools the soak away fast.
    if (m_intercoolerSpray) {
        m_intercoolerSoak += (0.0 - m_intercoolerSoak) * (dt / (0.5 + dt));
        m_intercoolerSoak = std::fmin(1.0, std::fmax(0.0, m_intercoolerSoak));
    }
    else {
        const double load = (m_parameters.enabled && maxBoost > 0.0)
            ? std::fmin(1.0, std::fmax(0.0, m_boost / maxBoost))
            : 0.0;
        double tau = std::fmax(0.05, m_parameters.intercoolerThermalResponse);
        if (m_parameters.intercoolerWaterAir) tau *= 2.5;
        if (load < m_intercoolerSoak) tau *= 2.0;
        m_intercoolerSoak += (load - m_intercoolerSoak) * (dt / (tau + dt));
        m_intercoolerSoak = std::fmin(1.0, std::fmax(0.0, m_intercoolerSoak));
    }

    // ---- Sequential secondary gate ---------------------------------------
    // The secondary stage only feeds the intake once the engine reaches the
    // transition rpm (smoothstep over the transition width).
    double sequentialGate = 1.0;
    if (m_parameters.sequentialRole == 2) {
        const double transition =
            units::toRpm(m_parameters.sequentialTransitionRpm);
        const double width = std::fmax(1.0,
            units::toRpm(m_parameters.sequentialTransitionWidth));
        double r = (engineRpm - transition) / width;
        r = std::fmin(1.0, std::fmax(0.0, r));
        sequentialGate = r * r * (3.0 - 2.0 * r);
    }

    // ---- Exhaust backpressure --------------------------------------------
    // Turbine inlet pressure grows with exhaust flow (engine speed). A
    // restrictive turbine makes the engine pump the exhaust out against it,
    // which costs boost at high rpm.
    const double flowRpm =
        std::fmax(500.0, units::toRpm(m_parameters.spoolFullRpm));
    const double rpmNorm = std::fmin(2.0, std::fmax(0.0, engineRpm / flowRpm));
    const double backpressure =
        std::fmin(2.0, std::fmax(0.0, m_parameters.exhaustBackpressure));
    const double backpressureLoss =
        std::fmin(0.35, 0.05 * backpressure * rpmNorm * rpmNorm);

    // ---- Boost creep ------------------------------------------------------
    // Above creep_start_rpm the wastegate runs out of bypass flow, so the
    // boost climbs past max_boost toward (1 + boost_creep) * max_boost. A
    // screamer pipe (external wastegate) vents freely and halves the creep.
    double creep = 0.0;
    {
        const double creepAmount =
            std::fmin(1.0, std::fmax(0.0, m_parameters.boostCreep));
        if (creepAmount > 0.0) {
            const double startRpm = units::toRpm(m_parameters.creepStartRpm);
            const double endRpm = std::fmax(flowRpm, startRpm + 1000.0);
            if (engineRpm > startRpm && endRpm > startRpm) {
                double r = (engineRpm - startRpm) / (endRpm - startRpm);
                r = std::fmin(1.0, std::fmax(0.0, r));
                creep = creepAmount * r * r
                    * (m_parameters.externalWastegate ? 0.5 : 1.0);
            }
        }
    }
    m_creep = creep;

    m_turbinePressure = m_parameters.ambientPressure
        + backpressure * (0.6 * maxBoost * m_spool
            + 0.25 * m_parameters.ambientPressure * rpmNorm * rpmNorm);

    m_boost = maxBoost * m_spool * sequentialGate
        * (1.0 + creep) * (1.0 - backpressureLoss);

    m_shaftSpeed = m_parameters.maxShaftSpeed
        * ((m_parameters.superchargerType > 0) ? shaftDrive : m_spool);

    // Belt drive: a supercharger is spun by the crank through a belt, so it
    // costs engine power. Estimate the compression work from the airflow the
    // engine pumps through the blower:
    //   drive power  = mass flow * specific compression work / efficiency
    //   drive torque = drive power / crank angular velocity
    // Roots / twin-screw boost rises with rpm -> power ~ rpm^2; the
    // centrifugal boost rises with rpm^2 -> power ~ rpm^3, so it gets more
    // expensive as the revs climb. Low compressor_efficiency (e.g. a roots
    // blower) also means more drive loss for the same boost.
    m_driveTorque = 0.0;
    if (m_parameters.enabled
        && m_parameters.superchargerType > 0
        && m_parameters.driveLoss > 0.0
        && m_engineDisplacement > 0.0
        && engineRpm > 1.0
        && m_boost > 0.0)
    {
        const double chargePressure = getCompressorPressure();
        const double chargeTemperature = getCompressorTemperature();
        const double pressureRatio = std::fmax(
            1.0, chargePressure / m_parameters.ambientPressure);

        // Volume flow through the engine at 100% volumetric efficiency
        const double volumeFlow =
            m_engineDisplacement * (engineRpm / 120.0);
        // Charge density entering the cylinders
        const double density =
            chargePressure / (287.05 * chargeTemperature);
        const double massFlow = volumeFlow * density;

        // Isentropic compression work per kg, divided by the compressor
        // efficiency (leaky / low-efficiency blowers cost more to spin)
        const double efficiency = std::fmin(
            1.0, std::fmax(0.05, m_parameters.compressorEfficiency));
        const double specificWork =
            1005.0 * m_parameters.ambientTemperature
            * (std::pow(pressureRatio, 0.2857) - 1.0) / efficiency;

        const double omega = engineRpm * (2.0 * constants::pi / 60.0);
        const double drivePower = massFlow * specificWork;
        m_driveTorque = m_parameters.driveLoss * drivePower / omega;
    }

    m_shaftAngle += m_shaftSpeed * dt;
    if (m_shaftAngle > 2.0 * constants::pi) {
        m_shaftAngle = std::fmod(m_shaftAngle, 2.0 * constants::pi);
    }
}

double Turbocharger::getShaftRpm() const {
    return units::toRpm(m_shaftSpeed);
}

double Turbocharger::getCompressorPressure() const {
    const double pressureDrop = std::min(1.0, std::max(0.0, m_parameters.intercoolerPressureDrop));

    return m_parameters.ambientPressure + m_boost * (1.0 - pressureDrop);
}

double Turbocharger::getCompressorTemperature() const {
    const double ambient = m_parameters.ambientTemperature;
    if (m_boost <= 0.0) return ambient;

    const double pressureRatio = getCompressorPressure() / m_parameters.ambientPressure;
    const double gamma = 0.2857;
    const double tIdeal = ambient * std::pow(pressureRatio, gamma);

    // Compressor map efficiency losses (choke / surge), then the intercooler:
    // its effectiveness drops as the core heat soaks.
    const double eff = std::min(1.0, std::max(0.05,
        m_parameters.compressorEfficiency * m_efficiencyScale));
    const double tCompressed = ambient + (tIdeal - ambient) / eff;

    const double icBase =
        std::min(1.0, std::max(0.0, m_parameters.intercoolerEfficiency));
    const double icSoak =
        std::min(1.0, std::max(0.0, m_parameters.intercoolerHeatSoak))
        * std::min(1.0, std::max(0.0, m_intercoolerSoak));
    const double ic = icBase * (1.0 - icSoak);

    return ambient + (tCompressed - ambient) * (1.0 - ic);
}
