#include "..\include\engine.h"
#include "../include/engine.h"

#include "../include/constants.h"
#include "../include/units.h"
#include "../include/fuel.h"
#include "../include/turbocharger.h"
#include "../include/piston_engine_simulator.h"

#include <cmath>
#include <assert.h>

Engine::Engine() {
    m_name = "";

    m_crankshafts = nullptr;
    m_cylinderBanks = nullptr;
    m_heads = nullptr;
    m_pistons = nullptr;
    m_connectingRods = nullptr;
    m_exhaustSystems = nullptr;
    m_intakes = nullptr;
    m_combustionChambers = nullptr;

    m_crankshaftCount = 0;
    m_cylinderBankCount = 0;
    m_cylinderCount = 0;
    m_intakeCount = 0;
    m_exhaustSystemCount = 0;
    m_starterSpeed = 0;
    m_starterTorque = 0;
    m_dynoMinSpeed = 0;
    m_dynoMaxSpeed = 0;
    m_dynoHoldStep = 0;
    m_redline = 0;
    m_displacement = 0.0;

    m_throttle = nullptr;
    m_turbochargerCount = 0;
    for (int i = 0; i < MaxTurbochargers; ++i) {
        m_turbochargers[i] = nullptr;
    }
    m_throttleValue = 0.0;

    m_initialSimulationFrequency = 10000.0;
    m_initialHighFrequencyGain = 0.01;
    m_initialJitter = 0.5;
    m_initialNoise = 1.0;
    m_initialPopsVolume = 1.0;
    m_initialTwoStepVolume = 1.0;
    m_heatTransferCoefficient = 100.0;
    m_blockTemperature = units::celcius(90.0);
    m_convolution = 1.0;

    m_waterMethEnabled = false;
    m_waterMethStartBoost = 0.4 * units::bar;
    m_waterMethFullBoost = 0.8 * units::bar;
    m_waterMethCooling = 35.0;
    m_waterMethTankCapacity = 4.0 * units::L;
    m_waterMethSprayRate = 0.25 * units::L / units::minute;
    m_waterMethRemaining = 0.0;
    m_waterMethFlow = 0.0;
}

Engine::~Engine() {
    assert(m_crankshafts == nullptr);
    assert(m_cylinderBanks == nullptr);
    assert(m_pistons == nullptr);
    assert(m_connectingRods == nullptr);
    assert(m_heads == nullptr);
    assert(m_exhaustSystems == nullptr);
    assert(m_intakes == nullptr);
    assert(m_combustionChambers == nullptr);
}

void Engine::initialize(const Parameters &params) {
    m_crankshaftCount = params.crankshaftCount;
    m_cylinderCount = params.cylinderCount;
    m_cylinderBankCount = params.cylinderBanks;
    m_exhaustSystemCount = params.exhaustSystemCount;
    m_intakeCount = params.intakeCount;
    m_starterTorque = params.starterTorque;
    m_starterSpeed = params.starterSpeed;
    m_dynoMinSpeed = params.dynoMinSpeed;
    m_dynoMaxSpeed = params.dynoMaxSpeed;
    m_dynoHoldStep = params.dynoHoldStep;
    m_redline = params.redline;
    m_name = params.name;
    m_throttle = params.throttle;
    m_initialHighFrequencyGain = params.initialHighFrequencyGain;
    m_initialSimulationFrequency = params.initialSimulationFrequency;
    m_initialJitter = params.initialJitter;
    m_initialNoise = params.initialNoise;
    m_initialPopsVolume = params.initialPopsVolume;
    m_initialPopsSound = params.initialPopsSound;
    m_initialTwoStepVolume = params.initialTwoStepVolume;
    m_initialTwoStepSound = params.initialTwoStepSound;
    m_heatTransferCoefficient = params.heatTransferCoefficient;
    m_blockTemperature = params.blockTemperature;
    m_convolution = params.convolution;
    m_twincharged = params.twincharged;
    m_compoundTurbo = params.compoundTurbo;
    m_gear = -1;
    m_exhaustCutout = false;

    m_waterMethEnabled = params.waterMethEnabled;
    m_waterMethStartBoost = params.waterMethStartBoost;
    m_waterMethFullBoost = params.waterMethFullBoost;
    m_waterMethCooling = params.waterMethCooling;
    m_waterMethTankCapacity = params.waterMethTankCapacity;
    m_waterMethSprayRate = params.waterMethSprayRate;
    m_waterMethRemaining = params.waterMethTankCapacity;
    m_waterMethFlow = 0.0;

    m_nitrousEnabled = params.nitrousEnabled;
    m_nitrousBottleMass = params.nitrousBottleMass;
    m_nitrousFlowRate = params.nitrousFlowRate;
    m_nitrousCooling = params.nitrousCooling;
    m_nitrousRemaining = params.nitrousBottleMass;
    m_nitrousFiring = false;
    m_nitrousFlow = 0.0;

    m_boostLimit = params.boostLimit;
    m_consequencesEnabled = true;
    m_overboostCut = false;
    m_knocking = false;
    m_knockLevel = 0.0;
    m_tractionCut = 0.0;

    m_crankshafts = new Crankshaft[m_crankshaftCount];
    m_cylinderBanks = new CylinderBank[m_cylinderBankCount];
    m_heads = new CylinderHead[m_cylinderBankCount];
    m_pistons = new Piston[m_cylinderCount];
    m_connectingRods = new ConnectingRod[m_cylinderCount];
    m_exhaustSystems = new ExhaustSystem[m_exhaustSystemCount];
    m_intakes = new Intake[m_intakeCount];
    m_combustionChambers = new CombustionChamber[m_cylinderCount];

    for (int i = 0; i < m_exhaustSystemCount; ++i) {
        m_exhaustSystems[i].m_index = i;
    }

    for (int i = 0; i < m_cylinderCount; ++i) {
        m_combustionChambers[i].setEngine(this);
    }

    m_turbochargerCount = 0;
    for (int i = 0; i < MaxTurbochargers; ++i) {
        m_turbochargers[i] = nullptr;
    }
    for (int i = 0; i < params.turbochargerCount && i < MaxTurbochargers; ++i) {
        m_turbochargers[i] = params.turbochargers[i];
        ++m_turbochargerCount;
    }
}

void Engine::destroy() {
    for (int i = 0; i < m_crankshaftCount; ++i) {
        m_crankshafts[i].destroy();
    }

    for (int i = 0; i < m_cylinderCount; ++i) {
        m_pistons[i].destroy();
        m_connectingRods[i].destroy();
        m_combustionChambers[i].destroy();
    }

    for (int i = 0; i < m_exhaustSystemCount; ++i) {
        m_exhaustSystems[i].destroy();
    }

    for (int i = 0; i < m_intakeCount; ++i) {
        m_intakes[i].destroy();
    }

    m_ignitionModule.destroy();

    if (m_throttle != nullptr) delete m_throttle;
    for (int i = 0; i < MaxTurbochargers; ++i) {
        if (m_turbochargers[i] != nullptr) delete m_turbochargers[i];
        m_turbochargers[i] = nullptr;
    }
    m_turbochargerCount = 0;
    if (m_crankshafts != nullptr) delete[] m_crankshafts;
    if (m_cylinderBanks != nullptr) delete[] m_cylinderBanks;
    if (m_heads != nullptr) delete[] m_heads;
    if (m_pistons != nullptr) delete[] m_pistons;
    if (m_connectingRods != nullptr) delete[] m_connectingRods;
    if (m_exhaustSystems != nullptr) delete[] m_exhaustSystems;
    if (m_intakes != nullptr) delete[] m_intakes;
    if (m_combustionChambers != nullptr) delete[] m_combustionChambers;

    m_crankshafts = nullptr;
    m_cylinderBanks = nullptr;
    m_pistons = nullptr;
    m_connectingRods = nullptr;
    m_heads = nullptr;
    m_exhaustSystems = nullptr;
    m_intakes = nullptr;
    m_combustionChambers = nullptr;
    m_throttle = nullptr;
}

Crankshaft *Engine::getOutputCrankshaft() const {
    return &m_crankshafts[0];
}

void Engine::setSpeedControl(double s) {
    m_throttle->setSpeedControl(s);
}

double Engine::getSpeedControl() {
    return m_throttle->getSpeedControl();
}

void Engine::setThrottle(double throttle) {
    for (int i = 0; i < m_intakeCount; ++i) {
        m_intakes[i].m_throttle = throttle;
    }

    m_throttleValue = throttle;
}

double Engine::getThrottle() const {
    return m_throttleValue;
}

double Engine::getThrottlePlateAngle() const {
    return (1 - m_intakes[0].getThrottlePlatePosition()) * (constants::pi / 2);
}

bool placeRod(
    const ConnectingRod &rod,
    const CylinderBank &bank,
    const Crankshaft &crankshaft,
    double crankshaftAngle,
    double *p_x,
    double *p_y,
    double *theta,
    double *s)
{
    double p_x_0, p_y_0, l_x, l_y, theta_0;
    if (rod.getMasterRod() != nullptr) {
        double s;
        const bool succeeded = placeRod(
            *rod.getMasterRod(),
            *rod.getMasterRod()->getPiston()->getCylinderBank(),
            *rod.getCrankshaft(),
            crankshaftAngle,
            &p_x_0,
            &p_y_0,
            &theta_0,
            &s);

        if (!succeeded) {
            return false;
        }

        rod.getMasterRod()->getRodJournalPositionLocal(rod.getPiston()->getCylinderIndex(), &l_x, &l_y);
    }
    else {
        theta_0 = crankshaftAngle;
        p_x_0 = rod.getCrankshaft()->getPosX();
        p_y_0 = rod.getCrankshaft()->getPosY();
        rod.getCrankshaft()->getRodJournalPositionLocal(rod.getPiston()->getCylinderIndex(), &l_x, &l_y);
    }

    const double dx = std::cos(theta_0);
    const double dy = std::sin(theta_0);
    *p_x = p_x_0 + (dx * l_x - dy * l_y);
    *p_y = p_y_0 + (dy * l_x + dx * l_y);

    // (bank->m_x + bank->m_dx * s - p_x)^2 + (bank->m_y + bank->m_dy * s - p_y)^2 = (rod->m_length)^2
    const double a = bank.getDx() * bank.getDx() + bank.getDy() * bank.getDy();
    const double b = -2 * bank.getDx() * ((*p_x) - bank.getX()) - 2 * bank.getDy() * ((*p_y) - bank.getY());
    const double c =
        ((*p_x) - bank.getX()) * ((*p_x) - bank.getX())
        + ((*p_y) - bank.getY()) * ((*p_y) - bank.getY())
        - rod.getLength() * rod.getLength();

    const double det = b * b - 4 * a * c;
    if (det < 0) return false;

    const double sqrt_det = std::sqrt(det);
    const double s0 = (-b + sqrt_det) / (2 * a);
    const double s1 = (-b - sqrt_det) / (2 * a);

    *s = std::max(s0, s1);
    if (*s < 0) return false;
   
    if (s != nullptr) {
        const double dx = (bank.getX() + bank.getDx() * (*s)) - (*p_x);
        const double dy = (bank.getY() + bank.getDy() * (*s)) - (*p_y);

        *theta = (dy > 0)
            ? std::acos(dx)
            : -std::acos(dx);
    }

    return true;
}

void Engine::calculateDisplacement() {
    // There is a closed-form/correct way to do this which I really
    // don't feel like deriving right now, so I'm just going with this
    // numerical approximation.
    constexpr int Resolution = 1000;

    double *min_s = new double[m_cylinderCount];
    double *max_s = new double[m_cylinderCount];

    for (int i = 0; i < m_cylinderCount; ++i) {
        min_s[i] = DBL_MAX;
        max_s[i] = -DBL_MAX;
    }

    for (int j = 0; j < Resolution; ++j) {
        const double crankshaftAngle = 2 * (j / static_cast<double>(Resolution)) * constants::pi;

        for (int i = 0; i < m_cylinderCount; ++i) {
            const Piston &piston = m_pistons[i];
            const CylinderBank &bank = *piston.getCylinderBank();
            const ConnectingRod &rod = *piston.getRod();
            const Crankshaft &shaft = *rod.getCrankshaft();

            double p_x, p_y;
            double theta;
            double s;
            if (!placeRod(
                rod,
                bank,
                shaft,
                crankshaftAngle,
                &p_x,
                &p_y,
                &theta,
                &s))
            {
                continue;
            }

            min_s[i] = std::min(min_s[i], s);
            max_s[i] = std::max(max_s[i], s);
        }
    }

    double displacement = 0;
    for (int i = 0; i < m_cylinderCount; ++i) {
        const Piston &piston = m_pistons[i];
        const CylinderBank &bank = *piston.getCylinderBank();

        if (min_s[i] < max_s[i]) {
            const double r = bank.getBore() / 2.0;
            displacement += constants::pi * r * r * (max_s[i] - min_s[i]);
        }
    }

    m_displacement = displacement;
}

double Engine::getIntakeFlowRate() const {
    double airIntake = 0;
    for (int i = 0; i < m_intakeCount; ++i) {
        airIntake += m_intakes[i].m_flowRate;
    }

    return airIntake;
}

void Engine::update(double dt) {
    m_throttle->update(dt, this);

    // Traction control cuts power by dropping sparks, not by touching the
    // throttle: the plate stays wherever the driver asks for it (full
    // throttle stays full throttle, like a real car's TC).
    m_ignitionModule.m_tractionCut =
        std::fmin(1.0, std::fmax(0.0, m_tractionCut));

    updateTurbochargers(dt);
}

void Engine::updateTurbochargers(double dt) {
    // getThrottle() is the throttle plate closedness (0 = wide open),
    // the turbochargers need the throttle openness
    const double throttleOpenness = 1.0 - getThrottle();
    const double engineRpm = getRpm();

    // Supercharger drive loss is sized from the displacement; the app calls
    // calculateDisplacement() on load, but other callers (e.g. the test
    // harness) may not have, so make sure it is available.
    if (m_displacement <= 0.0) {
        calculateDisplacement();
    }

    double ambientPressure = units::pressure(1.0, units::atm);
    double ambientTemperature = units::celcius(25.0);
    double totalBoost = 0.0;
    double temperatureWeightedSum = 0.0;
    double temperatureWeightSum = 0.0;
    bool anyEnabled = false;

    for (int i = 0; i < m_turbochargerCount; ++i) {
        Turbocharger *turbo = m_turbochargers[i];
        if (turbo == nullptr) continue;

        turbo->setEngineDisplacement(getDisplacement());
        turbo->setAntiLag(m_antiLag);
        turbo->update(dt, engineRpm, throttleOpenness, m_gear);

        if (!turbo->isEnabled()) continue;

        if (!anyEnabled) {
            ambientPressure = turbo->getParameters().ambientPressure;
            ambientTemperature = turbo->getParameters().ambientTemperature;
            anyEnabled = true;
        }

        // Boost pressures of multiple turbochargers combine (compound)
        const double boostContribution =
            turbo->getCompressorPressure() - turbo->getParameters().ambientPressure;
        totalBoost += boostContribution;

        const double weight = turbo->getSpool() + 1E-3;
        temperatureWeightedSum += turbo->getCompressorTemperature() * weight;
        temperatureWeightSum += weight;
    }

    double chargePressure = ambientPressure;
    double chargeTemperature = ambientTemperature;
    if ((m_twincharged || m_compoundTurbo) && anyEnabled) {
        // Twincharging / compound turbos: the stages are compounded in
        // series, so the pressure and temperature ratios multiply instead
        // of the boosts adding.
        double pressure = ambientPressure;
        double temperature = ambientTemperature;

        for (int i = 0; i < m_turbochargerCount; ++i) {
            Turbocharger *turbo = m_turbochargers[i];
            if (turbo == nullptr || !turbo->isEnabled()) continue;

            const double stageAmbientPressure =
                turbo->getParameters().ambientPressure;
            const double stageAmbientTemperature =
                turbo->getParameters().ambientTemperature;

            pressure *= turbo->getCompressorPressure() / stageAmbientPressure;
            temperature *=
                turbo->getCompressorTemperature() / stageAmbientTemperature;
        }

        chargePressure = pressure;
        chargeTemperature = temperature;
    }
    else if (anyEnabled) {
        chargePressure = ambientPressure + totalBoost;
        if (temperatureWeightSum > 0.0) {
            chargeTemperature = temperatureWeightedSum / temperatureWeightSum;
        }
    }

    // ---- Water-methanol injection ----------------------------------------
    // Sprays above waterMethStartBoost (full flow at waterMethFullBoost):
    // the evaporating mix cools the charge (denser air -> more power) and
    // the tank drains while it sprays.
    {
        double sprayTarget = 0.0;
        const double boost = chargePressure - ambientPressure;
        if (m_waterMethEnabled && m_waterMethRemaining > 0.0
            && m_waterMethFullBoost > m_waterMethStartBoost)
        {
            double r = (boost - m_waterMethStartBoost)
                / (m_waterMethFullBoost - m_waterMethStartBoost);
            sprayTarget = std::fmin(1.0, std::fmax(0.0, r));
        }

        const double tau = 0.15;
        m_waterMethFlow += (sprayTarget - m_waterMethFlow) * (dt / (tau + dt));
        if (m_waterMethFlow > 0.001 && m_waterMethRemaining > 0.0) {
            m_waterMethRemaining -= m_waterMethSprayRate * m_waterMethFlow * dt;
            if (m_waterMethRemaining < 0.0) m_waterMethRemaining = 0.0;
        }
        chargeTemperature -= m_waterMethCooling * m_waterMethFlow;
    }

    // ---- Fuel evaporative charge cooling ---------------------------------
    // E85 / methanol soak up heat when they evaporate in the intake.
    chargeTemperature -= m_fuel.getChargeCooling();
    chargeTemperature = std::fmax(chargeTemperature, 120.0);

    // ---- Nitrous oxide shot ([N6] arms, hold [N7] to spray) ----------------
    // While firing and the bottle has gas: the N2O (50% O2 / 50% N2) goes
    // into the intake as an oxygen-rich stoichiometric charge (more fuel
    // burns = more power) and cools the charge. The bottle drains at
    // nitrousFlowRate.
    m_nitrousFlow = 0.0;
    if (m_nitrousEnabled && m_nitrousFiring && m_nitrousRemaining > 0.0
        && m_nitrousFlowRate > 0.0)
    {
        const double flow = std::fmin(m_nitrousFlowRate,
            m_nitrousRemaining / std::fmax(dt, 1.0e-6));
        m_nitrousRemaining = std::fmax(0.0, m_nitrousRemaining - flow * dt);
        m_nitrousFlow = flow;
        chargeTemperature -= m_nitrousCooling * (flow / m_nitrousFlowRate);
        chargeTemperature = std::fmax(chargeTemperature, 100.0);
    }

    // ---- Consequences pack: overboost protection & knock ------------------
    // Turned off with the app's [J] toggle (for tuning without the cuts).
    if (!m_consequencesEnabled) {
        m_overboostCut = false;
        m_knocking = false;
        m_knockLevel = 0.0;
    }
    else {
        // Overboost protection: above boost_limit the ECU cuts spark until
        // the boost falls back below 90% of the limit (hysteresis).
        const double boost = chargePressure - ambientPressure;
        if (m_boostLimit > 0.0) {
            if (boost > m_boostLimit) {
                m_overboostCut = true;
            }
            else if (boost < m_boostLimit * 0.90) {
                m_overboostCut = false;
            }
        }
        else {
            m_overboostCut = false;
        }

        // Knock: when the charge pressure ratio and the charge temperature
        // get too high for the fuel's octane rating (0 = model off), the
        // engine knocks - the ignition module drops sparks.
        m_knocking = false;
        m_knockLevel = 0.0;
        const double octane = m_fuel.getOctane();
        if (octane > 0.0 && chargePressure > ambientPressure) {
            const double pressureRatio = chargePressure / ambientPressure;
            const double tempRatio = chargeTemperature / 298.15;
            const double knockIndex =
                (pressureRatio - 1.0) * tempRatio * tempRatio;
            const double threshold = 0.0137 * octane;
            if (knockIndex > threshold) {
                m_knocking = true;
                m_knockLevel = std::fmin(1.0,
                    (knockIndex - threshold) / threshold);
            }
        }
    }

    // Hand the cuts to the ignition module (spark cut = the power cut).
    m_ignitionModule.m_boostCut = m_overboostCut;
    m_ignitionModule.m_knockCut = m_knocking
        ? std::fmin(0.85, 0.3 + 0.7 * m_knockLevel)
        : 0.0;

    for (int i = 0; i < m_intakeCount; ++i) {
        m_intakes[i].m_chargePressure = chargePressure;
        m_intakes[i].m_chargeTemperature = chargeTemperature;

        if (m_nitrousFlow > 0.0 && m_intakeCount > 0) {
            // N2O: 44.013 g/mol. Split across the intakes.
            const double dn =
                (m_nitrousFlow / 0.044013) * dt / m_intakeCount;
            m_intakes[i].injectNitrous(dn, chargeTemperature);
        }
    }
}

void Engine::setExhaustCutout(bool cutout) {
    m_exhaustCutout = cutout;
    for (int i = 0; i < m_exhaustSystemCount; ++i) {
        m_exhaustSystems[i].setCutout(cutout);
    }
}

void Engine::setIntercoolerSpray(bool spray) {
    m_intercoolerSpray = spray;
    for (int i = 0; i < m_turbochargerCount; ++i) {
        if (m_turbochargers[i] != nullptr) {
            m_turbochargers[i]->setIntercoolerSpray(spray);
        }
    }
}

double Engine::getTurboDriveTorque() const {
    // Belt-driven superchargers are spun by the crankshaft, so they take
    // torque out of the engine (turbochargers report zero here).
    double torque = 0.0;
    for (int i = 0; i < m_turbochargerCount; ++i) {
        Turbocharger *turbo = m_turbochargers[i];
        if (turbo != nullptr && turbo->isEnabled()) {
            torque += turbo->getDriveTorque();
        }
    }

    return torque;
}

double Engine::getManifoldPressure() const {
    double pressureSum = 0.0;
    for (int i = 0; i < m_intakeCount; ++i) {
        pressureSum += m_intakes[i].m_system.pressure();
    }

    return pressureSum / m_intakeCount;
}

double Engine::getIntakeAfr() const {
    double totalOxygen = 0.0;
    double totalFuel = 0.0;
    for (int i = 0; i < m_intakeCount; ++i) {
        totalOxygen += m_intakes[i].m_system.n_o2();
        totalFuel += m_intakes[i].m_system.n_fuel();
    }

    constexpr double octaneMolarMass = units::mass(114.23, units::g);
    constexpr double oxygenMolarMass = units::mass(31.9988, units::g);

    if (totalFuel == 0) return 0;
    else {
        return
            (oxygenMolarMass * totalOxygen / 0.21)
            / (totalFuel * octaneMolarMass);
    }
}

double Engine::getExhaustO2() const {
    double totalInert = 0.0;
    double totalOxygen = 0.0;
    double totalFuel = 0.0;
    for (int i = 0; i < m_exhaustSystemCount; ++i) {
        totalInert += m_exhaustSystems[i].m_system.n_inert();
        totalOxygen += m_exhaustSystems[i].m_system.n_o2();
        totalFuel += m_exhaustSystems[i].m_system.n_fuel();
    }

    constexpr double octaneMolarMass = units::mass(114.23, units::g);
    constexpr double oxygenMolarMass = units::mass(31.9988, units::g);
    constexpr double nitrogenMolarMass = units::mass(28.014, units::g);

    if (totalFuel == 0) return 0;
    else {
        return
            (oxygenMolarMass * totalOxygen)
            / (
                totalFuel * octaneMolarMass
                + nitrogenMolarMass * totalInert
                + oxygenMolarMass * totalOxygen);
    }
}

void Engine::resetFuelConsumption() {
    for (int i = 0; i < m_intakeCount; ++i) {
        m_intakes[i].m_totalFuelInjected = 0;
    }
}

double Engine::getTotalFuelMassConsumed() const {
    double n_fuelConsumed = 0;
    for (int i = 0; i < m_intakeCount; ++i) {
        n_fuelConsumed += m_intakes[i].m_totalFuelInjected;
    }

    return n_fuelConsumed * m_fuel.getMolecularMass();
}

double Engine::getTotalVolumeFuelConsumed() const {
    return getTotalFuelMassConsumed() / m_fuel.getDensity();
}

int Engine::getMaxDepth() const {
    int maxDepth = 0;
    for (int i = 0; i < m_crankshaftCount; ++i) {
        maxDepth = std::max(m_crankshafts[i].getRodJournalCount(), maxDepth);
    }

    return maxDepth;
}

Simulator *Engine::createSimulator(Vehicle *vehicle, Transmission *transmission) {
    PistonEngineSimulator *simulator = new PistonEngineSimulator;
    Simulator::Parameters simulatorParams;
    simulatorParams.systemType = Simulator::SystemType::NsvOptimized;
    simulator->initialize(simulatorParams);

    simulator->loadSimulation(this, vehicle, transmission);
    simulator->setFluidSimulationSteps(8);

    return static_cast<Simulator *>(simulator);
}

double Engine::getRpm() const {
    if (m_crankshaftCount == 0) return 0;
    else return std::abs(units::toRpm(getCrankshaft(0)->m_body.v_theta));
}

double Engine::getSpeed() const {
    if (m_crankshaftCount == 0) return 0;
    else return std::abs(getCrankshaft(0)->m_body.v_theta);
}

bool Engine::isSpinningCw() const {
    return getOutputCrankshaft()->m_body.v_theta <= 0;
}
