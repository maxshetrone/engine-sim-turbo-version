#include "../include/driveline_constraint.h"

#include "../include/vehicle.h"

#include <cmath>
#include <cfloat>

DrivelineConstraint::DrivelineConstraint() : Constraint(1, 2) {
    m_vehicle = nullptr;
    m_twistAngle = 0.0;
    m_locked = false;
}

DrivelineConstraint::~DrivelineConstraint() {
    /* void */
}

void DrivelineConstraint::initialize(
    atg_scs::RigidBody *driveline,
    atg_scs::RigidBody *vehicleBody,
    Vehicle *vehicle)
{
    m_bodies[0] = driveline;
    m_bodies[1] = vehicleBody;
    m_vehicle = vehicle;
}

void DrivelineConstraint::applySpring(atg_scs::SystemState *system) {
    if (m_vehicle == nullptr) return;

    atg_scs::RigidBody *driveline = m_bodies[0];
    atg_scs::RigidBody *vehicleBody = m_bodies[1];
    if (driveline == nullptr || vehicleBody == nullptr) return;

    const int iDl = driveline->index;
    const int iV = vehicleBody->index;
    if (iDl < 0 || iV < 0) return; // not in the system yet

    const double dt = std::fmax(0.0, system->dt);
    const double omegaRel = system->v_theta[iDl] - system->v_theta[iV];

    m_twistAngle += omegaRel * dt;

    // Flex stop: clamp the twist. While the twist is held against the stop
    // the constraint locks the joint (v_bias = 0), so no spring torque is
    // applied here in that case.
    m_locked = false;
    const double maxFlex = m_vehicle->getMaxFlex();
    if (m_vehicle->getLimitFlex() && maxFlex > 0.0) {
        if (m_twistAngle > maxFlex) {
            m_twistAngle = maxFlex;
            m_locked = omegaRel > 0.0;
        }
        else if (m_twistAngle < -maxFlex) {
            m_twistAngle = -maxFlex;
            m_locked = omegaRel < 0.0;
        }
    }

    if (m_locked) return;

    // Spring-damper torque. Forward motion is negative rotation in this
    // simulator, so a driving (negative omegaRel) twist produces a negative
    // torque, which is applied to the car and reacted on the driveline.
    const double torque =
        m_vehicle->getStiffness() * m_twistAngle
        + m_vehicle->getDamping() * omegaRel;

    system->t[iDl] -= torque;
    system->t[iV] += torque;
}

void DrivelineConstraint::calculate(
        Output *output,
        atg_scs::SystemState *state)
{
    // Same relative-rotation joint as the rigid ClutchConstraint:
    // C_dot = omega(vehicle body) - omega(driveline).
    output->C[0] = 0;

    output->J[0][0] = 0.0;
    output->J[0][1] = 0.0;
    output->J[0][2] = -1.0; // body 1: the driveline

    output->J[0][3] = 0.0;
    output->J[0][4] = 0.0;
    output->J[0][5] = 1.0;  // body 2: the car

    for (int i = 0; i < 6; ++i) {
        output->J_dot[0][i] = 0.0;
    }

    output->ks[0] = 10.0;
    output->kd[0] = 1.0;
    output->v_bias[0] = 0.0;

    double limit = DBL_MAX;
    if (m_vehicle != nullptr && m_vehicle->getSimulateFlex() && !m_locked) {
        // Flex mode: the spring (DrivelineSpringForce) carries the coupling
        // torque; this row carries no impulse (limits [0, 0]) unless the
        // twist is against the flex stop, where it locks the joint.
        limit = 0.0;
    }

    output->limits[0][0] = -limit;
    output->limits[0][1] = limit;
}

DrivelineSpringForce::DrivelineSpringForce() {
    m_constraint = nullptr;
}

DrivelineSpringForce::~DrivelineSpringForce() {
    /* void */
}

void DrivelineSpringForce::apply(atg_scs::SystemState *system) {
    if (m_constraint != nullptr) {
        m_constraint->applySpring(system);
    }
}
