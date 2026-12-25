#include "../include/vehicle.h"

#include "../include/units.h"
#include "../include/utilities.h"

#include <cmath>

Vehicle::Vehicle() {
    m_rotatingMass = nullptr;
    m_mass = 0;
    m_dragCoefficient = 0;
    m_crossSectionArea = 0;
    m_diffRatio = 0;
    m_tireRadius = 0;
    m_travelledDistance = 0;
    m_rollingResistance = 0;
    m_stiffness = 0;
    m_damping = 0;
    m_maxFlex = 0;
    m_limitFlex = true;
    m_simulateFlex = false;
    m_maxBrakeForce = 0;
    m_maxBrakeTorque = 0;
    m_coeffStaticFriction = 0;
    m_coeffDynamicFriction = 0;
    m_wheelBase = 0;
    m_track = 0;
    m_centerOfMass = 0;
    m_weightTransferBias = 0;
    m_driveLayout = DriveLayout::Rwd;
    m_brake = 0;
}

Vehicle::~Vehicle() {
    /* void */
}

void Vehicle::initialize(const Parameters &params) {
    m_mass = params.mass;
    m_dragCoefficient = params.dragCoefficient;
    m_crossSectionArea = params.crossSectionArea;
    m_diffRatio = params.diffRatio;
    m_tireRadius = params.tireRadius;
    m_rollingResistance = params.rollingResistance;

    m_stiffness = params.stiffness;
    m_damping = params.damping;
    m_maxFlex = params.maxFlex;
    m_limitFlex = params.limitFlex;
    m_simulateFlex = params.simulateFlex;

    m_maxBrakeForce = params.maxBrakeForce;
    m_maxBrakeTorque = params.maxBrakeTorque;

    m_coeffStaticFriction = params.coeffStaticFriction;
    m_coeffDynamicFriction = params.coeffDynamicFriction;
    m_wheelBase = params.wheelBase;
    m_track = params.track;
    m_centerOfMass = params.centerOfMass;

    // v1.7.0: weight_transfer_bias 0 = auto by the drivetrain layout
    // (RWD 1.0, FWD ~0.62 front weight share, AWD 1.0).
    m_driveLayout = params.driveLayout;
    m_weightTransferBias = params.weightTransferBias;
    if (m_weightTransferBias <= 0.0) {
        m_weightTransferBias =
            (m_driveLayout == DriveLayout::Fwd) ? 0.62 : 1.0;
    }

    m_brake = 0.0;
    m_tractionControl = params.tractionControl;
}

void Vehicle::setBrake(double brake) {
    m_brake = clamp(brake, 0.0, 1.0);
}

double Vehicle::getBrakeForce() const {
    if (m_brake <= 0.0) return 0.0;

    const double forceFromTorque =
        (m_tireRadius > 1E-9) ? (m_maxBrakeTorque / m_tireRadius) : m_maxBrakeForce;
    const double maxForce = std::fmax(0.0, std::fmin(m_maxBrakeForce, forceFromTorque));

    return m_brake * maxForce;
}

void Vehicle::update(double dt) {
    m_travelledDistance += getSpeed() * dt;
}

void Vehicle::addToSystem(atg_scs::RigidBodySystem *system, atg_scs::RigidBody *rotatingMass) {
    m_rotatingMass = rotatingMass;
}

double Vehicle::getSpeed() const {
    const double E_r = 0.5 * m_rotatingMass->I * m_rotatingMass->v_theta * m_rotatingMass->v_theta;
    const double vehicleSpeed = std::sqrt(2 * E_r / m_mass);

    return vehicleSpeed;

    // E_r = 0.5 * I * v_theta^2
    // E_k = 0.5 * m * v^2
}

double Vehicle::linearForceToVirtualTorque(double force) const {
    const double rotationToKineticRatio =
        std::sqrt(m_rotatingMass->I / m_mass);
    return rotationToKineticRatio * force;
}
