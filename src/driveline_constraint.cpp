#include "../include/driveline_constraint.h"

#include "../include/vehicle.h"

#include <cmath>
#include <cfloat>

DrivelineConstraint::DrivelineConstraint() : Constraint(1, 2) {
    m_vehicle = nullptr;
    m_twistAngle = 0.0;
    m_locked = false;
    m_slipping = false;
    m_gripTorque = DBL_MAX;
}

double DrivelineConstraint::computeGripTorque(
        bool slipping,
        const atg_scs::SystemState *state) const
{
    if (m_vehicle == nullptr) return DBL_MAX;

    atg_scs::RigidBody *vehicleBody = m_bodies[1];
    if (vehicleBody == nullptr) return DBL_MAX;

    // The vehicle body's inertia is the car reflected through the current
    // gear: I = m * f^2, with f the effective radius (f = tire_radius /
    // (diff_ratio * gear_ratio)). Grip torque in this frame:
    //   T = mu * N * f = mu * (m * g) * sqrt(I / m) = mu * g * sqrt(m * I)
    const double m = vehicleBody->m;
    const double I = vehicleBody->I;
    if (m <= 1.5 || I <= 1.0e-9) {
        // Neutral / placeholder inertia: nothing meaningful to limit grip
        // against (the clutch is disconnected in neutral anyway).
        return DBL_MAX;
    }

    const double mu = slipping
        ? m_vehicle->getCoeffDynamicFriction()
        : m_vehicle->getCoeffStaticFriction();
    if (mu <= 0.0) return DBL_MAX;

    // Weight transfer (v1.7.0: by drivetrain layout):
    //   RWD - the normal load on the driven axle is the static share
    //         (weight_transfer_bias) plus the longitudinal transfer
    //         (CG height / wheelbase) * a/g: accelerating loads the rear,
    //         braking unloads it.
    //   FWD - the front axle drives, so acceleration UNLOADS it: the
    //         transfer term is subtracted (braking loads the front).
    //   AWD - every wheel is driven: the whole weight grips (factor 1).
    const Vehicle::DriveLayout layout = m_vehicle->getDriveLayout();
    double loadFactor = 1.0;
    if (layout != Vehicle::DriveLayout::Awd) {
        loadFactor = m_vehicle->getWeightTransferBias();
        if (state != nullptr) {
            const int iV = vehicleBody->index;
            const double wheelBase = m_vehicle->getWheelBase();
            const double cgHeight = m_vehicle->getCenterOfMass();
            if (iV >= 0 && iV < state->n
                && wheelBase > 1.0e-6 && cgHeight > 0.0)
            {
                // Forward motion is negative rotation: forward acceleration
                // is a negative angular acceleration of the reflected car.
                const double f = std::sqrt(I / m);
                const double accelG = (-state->a_theta[iV] * f) / 9.81;
                const double transfer = (cgHeight / wheelBase) * accelG;

                if (layout == Vehicle::DriveLayout::Fwd) loadFactor -= transfer;
                else loadFactor += transfer;
            }
        }
        loadFactor = std::fmin(1.8, std::fmax(0.05, loadFactor));
    }

    return mu * 9.81 * std::sqrt(m * I) * loadFactor;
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
    m_slipSpeed = omegaRel;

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
    double torque =
        m_vehicle->getStiffness() * m_twistAngle
        + m_vehicle->getDamping() * omegaRel;

    // Tire grip: the driveline can only push as hard as the tires grip. When
    // the spring torque exceeds the static grip the tires spin and only the
    // dynamic grip is transmitted.
    const double gripStatic = computeGripTorque(false, system);
    if (gripStatic < DBL_MAX) {
        const double magnitude = std::fabs(torque);
        m_slipping = (magnitude > gripStatic);
        const double grip = m_slipping
            ? computeGripTorque(true, system)
            : gripStatic;
        m_gripTorque = grip;
        if (magnitude > grip) {
            torque = (torque < 0.0) ? -grip : grip;
        }
    }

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
    else if (!m_locked) {
        // Rigid mode: lock the driveline to the car up to the tire grip
        // limit. The torque delivered last step tells whether the tires were
        // at (or past) the grip limit; while they spin only the dynamic grip
        // is available, and they grip again once the coupling torque drops
        // below it and the wheels have caught up with the road.
        const double gripStatic = computeGripTorque(false, state);
        if (gripStatic < DBL_MAX) {
            const double gripDynamic = computeGripTorque(true, state);
            const double appliedTorque = std::fabs(F_t[0][1]);

            double slipSpeed = 0.0;
            if (m_bodies[0] != nullptr && m_bodies[1] != nullptr) {
                const int iDl = m_bodies[0]->index;
                const int iV = m_bodies[1]->index;
                if (iDl >= 0 && iV >= 0 && iDl < state->n && iV < state->n) {
                    slipSpeed = state->v_theta[iDl] - state->v_theta[iV];
                }
            }
            m_slipSpeed = slipSpeed;

            if (!m_slipping) {
                if (appliedTorque >= gripStatic * 0.98) {
                    m_slipping = true;
                }
            }
            else if (appliedTorque < gripDynamic * 0.98
                && std::fabs(slipSpeed) < 1.0)
            {
                m_slipping = false;
            }

            m_gripTorque = m_slipping ? gripDynamic : gripStatic;
            limit = m_gripTorque;
        }
        else {
            m_slipping = false;
            m_gripTorque = DBL_MAX;
            limit = DBL_MAX;
        }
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
