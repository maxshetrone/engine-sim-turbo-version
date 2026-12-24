#include "../include/intake.h"

#include "../include/units.h"

#include <cmath>

Intake::Intake() {
    m_inputFlowK = 0;
    m_idleFlowK = 0;
    m_flow = 0;
    m_throttle = 1.0;
    m_chargePressure = units::pressure(1.0, units::atm);
    m_chargeTemperature = units::celcius(25.0);
    m_idleThrottlePlatePosition = 0.0;
    m_crossSectionArea = 0.0;
    m_flowRate = 0;
    m_totalFuelInjected = 0;
    m_molecularAfr = 0;
    m_runnerLength = 0;
}

Intake::~Intake() {
    /* void */
}

void Intake::initialize(Parameters &params) {
    const double width = std::sqrt(params.CrossSectionArea);
    m_system.initialize(
        units::pressure(1.0, units::atm),
        params.volume,
        units::celcius(25.0));
    m_system.setGeometry(
        width,
        params.volume / params.CrossSectionArea,
        1.0,
        0.0);

    m_atmosphere.initialize(
        units::pressure(1.0, units::atm),
        units::volume(1000.0, units::m3),
        units::celcius(25.0));
    m_atmosphere.setGeometry(
        units::distance(100.0, units::m),
        units::distance(100.0, units::m),
        1.0,
        0.0);

    m_inputFlowK = params.InputFlowK;
    m_molecularAfr = params.MolecularAfr;
    m_idleFlowK = params.IdleFlowK;
    m_idleThrottlePlatePosition = params.IdleThrottlePlatePosition;
    m_runnerLength = params.RunnerLength;
    m_crossSectionArea = params.CrossSectionArea;
    m_velocityDecay = params.VelocityDecay;
    m_runnerFlowRate = params.RunnerFlowRate;
}

void Intake::destroy() {
    /* void */
}

void Intake::process(double dt) {
    const double ideal_afr = 0.8 * m_molecularAfr * 4;
    const double current_afr = (m_system.mix().p_o2 + m_system.mix().p_inert) / m_system.mix().p_fuel;

    const double p_air = ideal_afr / (1 + ideal_afr);
    GasSystem::Mix fuelAirMix;
    fuelAirMix.p_fuel = 1 - p_air;
    fuelAirMix.p_inert = p_air * 0.75;
    fuelAirMix.p_o2 = p_air * 0.25;

    const double idle_afr = 2.0;
    const double p_idle_air = idle_afr / (1 + idle_afr);
    GasSystem::Mix fuelMix;
    fuelMix.p_fuel = (1.0 - p_idle_air);
    fuelMix.p_inert = p_idle_air * 0.75;
    fuelMix.p_o2 = p_idle_air * 0.25;

    const double throttle = getThrottlePlatePosition();
    const double flowAttenuation = std::cos(throttle * constants::pi / 2);

    GasSystem::FlowParameters flowParams;
    flowParams.crossSectionArea_0 = units::area(10, units::m2);
    flowParams.crossSectionArea_1 = m_crossSectionArea;
    flowParams.direction_x = 0.0;
    flowParams.direction_y = -1.0;
    flowParams.dt = dt;

    // Air fed into the intake plenum. When the engine has turbochargers the
    // engine sets m_chargePressure/m_chargeTemperature to the compressor
    // outlet conditions (after the intercooler) instead of ambient air.
    const double chargePressure = m_chargePressure;
    const double chargeTemperature = m_chargeTemperature;

    m_atmosphere.reset(chargePressure, chargeTemperature, fuelAirMix);
    flowParams.system_0 = &m_atmosphere;
    flowParams.system_1 = &m_system;
    flowParams.k_flow = flowAttenuation * m_inputFlowK;
    m_flow = m_system.flow(flowParams);

    m_atmosphere.reset(chargePressure, chargeTemperature, fuelMix);
    flowParams.system_0 = &m_atmosphere;
    flowParams.system_1 = &m_system;
    flowParams.k_flow = m_idleFlowK;
    const double idleCircuitFlow = m_system.flow(flowParams);

    m_system.dissipateExcessVelocity();
    m_system.updateVelocity(dt, m_velocityDecay);

    if (m_flow > 0) {
        m_totalFuelInjected += fuelAirMix.p_fuel * m_flow;
    }

    if (idleCircuitFlow > 0) {
        m_totalFuelInjected += fuelMix.p_fuel * idleCircuitFlow;
    }
}

void Intake::injectNitrous(double dn, double temperature) {
    if (dn <= 0.0) return;

    const double ideal_afr = 0.8 * m_molecularAfr * 4;
    const double p_air = ideal_afr / (1 + ideal_afr);

    // N2O -> 50% O2 / 50% N2 (twice the oxygen share of the sim's air, which
    // is 25% O2 / 75% inert): half as much "air" carries the same oxygen.
    // Keep the stoichiometric fuel ratio of the normal fuel/air mix.
    const double p_air_n = p_air / (2.0 - p_air);
    GasSystem::Mix nitrousMix;
    nitrousMix.p_fuel = 1.0 - p_air_n;
    nitrousMix.p_o2 = 0.5 * p_air_n;
    nitrousMix.p_inert = 0.5 * p_air_n;

    m_system.gainN(
        dn,
        GasSystem::kineticEnergyPerMol(
            temperature, m_system.degreesOfFreedom()),
        nitrousMix);
    m_totalFuelInjected += nitrousMix.p_fuel * dn;
}
