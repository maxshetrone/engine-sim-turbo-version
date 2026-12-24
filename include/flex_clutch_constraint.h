#ifndef ATG_ENGINE_SIM_FLEX_CLUTCH_CONSTRAINT_H
#define ATG_ENGINE_SIM_FLEX_CLUTCH_CONSTRAINT_H

#include "scs.h"

// Flexible clutch: a torsional spring-damper between the engine crankshaft
// (body 1) and the driveline input mass (body 2). The transmitted torque is
// capped by the clutch friction capacity (m_maxTorque), and the twist angle
// is optionally capped by m_maxFlex (a hard-stop clutch disc).
//
// Implemented as a soft constraint: instead of driving the relative angle to
// zero (like the rigid ClutchConstraint), its v_bias asks the solver for the
// relative velocity change produced by the spring-damper torque, still under
// the same +/- m_maxTorque limits (so the clutch slips when the friction
// limit is exceeded).
class FlexClutchConstraint : public atg_scs::Constraint {
    public:
        FlexClutchConstraint();
        virtual ~FlexClutchConstraint();

        void setBody1(atg_scs::RigidBody *body) { m_bodies[0] = body; }
        void setBody2(atg_scs::RigidBody *body) { m_bodies[1] = body; }

        virtual void calculate(Output *output, atg_scs::SystemState *state) override;

        void reset() { m_twistAngle = 0.0; }

        // Current twist of the clutch disc, in radians
        double getTwistAngle() const { return m_twistAngle; }

        double m_maxTorque;
        double m_stiffness;   // N*m/rad
        double m_damping;     // N*m*s/rad
        double m_maxFlex;     // rad
        bool m_limitFlex;

    protected:
        double m_twistAngle;
};

#endif /* ATG_ENGINE_SIM_FLEX_CLUTCH_CONSTRAINT_H */
