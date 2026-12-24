#include "../include/flex_clutch_constraint.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

FlexClutchConstraint::FlexClutchConstraint() : Constraint(1, 2) {
    m_maxTorque = 0.0;
    m_stiffness = 0.0;
    m_damping = 0.0;
    m_maxFlex = 0.0;
    m_limitFlex = true;
    m_twistAngle = 0.0;
}

FlexClutchConstraint::~FlexClutchConstraint() {
    /* void */
}

void FlexClutchConstraint::calculate(
        Output *output,
        atg_scs::SystemState *state)
{
    // Same relative-rotation joint as the rigid ClutchConstraint:
    // C_dot = omega(body2) - omega(body1).
    output->C[0] = 0;

    output->J[0][0] = 0.0;
    output->J[0][1] = 0.0;
    output->J[0][2] = -1.0; // body 1: the engine crankshaft

    output->J[0][3] = 0.0;
    output->J[0][4] = 0.0;
    output->J[0][5] = 1.0;  // body 2: the driveline input mass

    for (int i = 0; i < 6; ++i) {
        output->J_dot[0][i] = 0.0;
    }

    output->ks[0] = 10.0;
    output->kd[0] = 1.0;

    atg_scs::RigidBody *engine = m_bodies[0];
    atg_scs::RigidBody *driveline = m_bodies[1];

    const double dt = std::fmax(0.0, state->dt);
    const double omegaRel = engine->v_theta - driveline->v_theta;
    const double maxTorque = std::fmax(0.0, m_maxTorque);

    if (maxTorque <= 1E-9) {
        // Clutch fully disengaged (neutral or pedal down): no torque and the
        // disc relaxes back to zero twist.
        m_twistAngle = 0.0;

        output->v_bias[0] = omegaRel;
        output->limits[0][0] = 0.0;
        output->limits[0][1] = 0.0;
        return;
    }

    m_twistAngle += omegaRel * dt;

    // When the twist reaches the flex stop the disc locks (it can twist no
    // further), so the constraint solves for zero relative velocity with the
    // torque limited by the clutch friction capacity instead.
    bool locked = false;
    if (m_limitFlex && m_maxFlex > 0.0) {
        if (m_twistAngle > m_maxFlex) {
            m_twistAngle = m_maxFlex;
            locked = omegaRel > 0.0;
        }
        else if (m_twistAngle < -m_maxFlex) {
            m_twistAngle = -m_maxFlex;
            locked = omegaRel < 0.0;
        }
    }

    if (locked) {
        output->v_bias[0] = 0.0;
    }
    else {
        // Spring-damper torque on the driveline (positive = engine drives it)
        double torque = m_stiffness * m_twistAngle + m_damping * omegaRel;
        torque = std::min(maxTorque, std::max(-maxTorque, torque));

        // Ask the solver for the relative velocity change this torque would
        // cause in one step: the solver still enforces the friction limits,
        // so the clutch slips when the spring torque exceeds them.
        const double invI1 = (engine->I > 1E-9) ? 1.0 / engine->I : 0.0;
        const double invI2 = (driveline->I > 1E-9) ? 1.0 / driveline->I : 0.0;
        output->v_bias[0] = omegaRel - torque * dt * (invI1 + invI2);
    }

    output->limits[0][0] = -maxTorque;
    output->limits[0][1] = maxTorque;
}
