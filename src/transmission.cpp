#include "../include/transmission.h"

#include "../include/units.h"

#include <cmath>

Transmission::Transmission() {
    m_gear = -1;
    m_newGear = -1;
    m_gearCount = 0;
    m_gearRatios = nullptr;
    m_maxClutchTorque = units::torque(1000.0, units::ft_lb);
    m_drivelineConstraint = nullptr;
    m_drivelineMass = nullptr;
    m_vehicleMass = nullptr;
    m_vehicle = nullptr;
    m_clutchPressure = 0.0;
    m_maxClutchFlex = 5.0 * units::deg;
    m_limitClutchFlex = true;
    m_clutchStiffness = units::torque(100.0, units::ft_lb) / units::deg;
    m_clutchDamping = 1.0;
    m_simulateFlex = false;
}

Transmission::~Transmission() {
    if (m_gearRatios != nullptr) {
        delete[] m_gearRatios;
    }

    m_gearRatios = nullptr;
}

void Transmission::initialize(const Parameters &params) {
    m_gearCount = params.GearCount;
    m_maxClutchTorque = params.MaxClutchTorque;
    m_maxClutchFlex = params.MaxClutchFlex;
    m_limitClutchFlex = params.LimitClutchFlex;
    m_clutchStiffness = params.ClutchStiffness;
    m_clutchDamping = params.ClutchDamping;
    m_simulateFlex = params.SimulateFlex;
    m_autoShift = params.AutoShift;
    m_upshiftRpm = params.UpshiftRpm;
    m_downshiftRpm = params.DownshiftRpm;
    m_gearRatios = new double[params.GearCount];
    memcpy(m_gearRatios, params.GearRatios, sizeof(double) * m_gearCount);
}

void Transmission::update(double dt) {
    const double maxTorque = (m_gear == -1)
        ? 0.0
        : m_maxClutchTorque * m_clutchPressure;

    m_clutchConstraint.m_minTorque = -maxTorque;
    m_clutchConstraint.m_maxTorque = maxTorque;

    m_flexClutchConstraint.m_maxTorque = maxTorque;
    m_flexClutchConstraint.m_stiffness = m_clutchStiffness;
    m_flexClutchConstraint.m_damping = m_clutchDamping;
    m_flexClutchConstraint.m_maxFlex = m_maxClutchFlex;
    m_flexClutchConstraint.m_limitFlex = m_limitClutchFlex;
}

void Transmission::addToSystem(
    atg_scs::RigidBodySystem *system,
    atg_scs::RigidBody *drivelineMass,
    atg_scs::RigidBody *vehicleMass,
    Vehicle *vehicle,
    Engine *engine)
{
    m_drivelineMass = drivelineMass;
    m_vehicleMass = vehicleMass;
    m_vehicle = vehicle;

    m_clutchConstraint.setBody1(&engine->getOutputCrankshaft()->m_body);
    m_clutchConstraint.setBody2(m_drivelineMass);

    m_flexClutchConstraint.setBody1(&engine->getOutputCrankshaft()->m_body);
    m_flexClutchConstraint.setBody2(m_drivelineMass);
    m_flexClutchConstraint.reset();

    if (m_simulateFlex) {
        system->addConstraint(&m_flexClutchConstraint);
    }
    else {
        system->addConstraint(&m_clutchConstraint);
    }
}

void Transmission::changeGear(int newGear) {
    if (newGear < -1 || newGear >= m_gearCount) return;
    else if (newGear != -1) {
        const double m_car = m_vehicle->getMass();
        const double gear_ratio = m_gearRatios[newGear];
        const double diff_ratio = m_vehicle->getDiffRatio();
        const double tire_radius = m_vehicle->getTireRadius();
        const double f = tire_radius / (diff_ratio * gear_ratio);

        // The car body carries the vehicle inertia reflected through the new
        // gear ratio; the driveline keeps its (small) own inertia.
        //
        // A shift must not change the car's speed: v = omega * f and
        // I = m * f^2, so the vehicle body's omega scales with
        // f_old / f_new = sqrt(I_old / I_new). The driveline's own spin
        // (e.g. a spinning tire at the limiter) is NOT converted into road
        // speed - that energy is dropped here and the engine side is left to
        // the clutch.
        const double new_I = m_car * f * f;
        const double old_I = (m_vehicleMass->I > 1E-9) ? m_vehicleMass->I : new_I;
        const double new_v_theta =
            m_vehicleMass->v_theta * std::sqrt(old_I / new_I);

        m_vehicleMass->I = new_I;
        m_vehicleMass->p_x = m_vehicleMass->p_y = 0;
        m_vehicleMass->m = m_car;
        m_vehicleMass->v_theta = new_v_theta;

        m_drivelineMass->p_x = m_drivelineMass->p_y = 0;
        m_drivelineMass->v_theta = new_v_theta;
    }

    m_flexClutchConstraint.reset();
    if (m_drivelineConstraint != nullptr) m_drivelineConstraint->reset();
    m_gear = newGear;
}
