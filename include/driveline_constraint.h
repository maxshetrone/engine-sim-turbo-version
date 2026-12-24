#ifndef ATG_ENGINE_SIM_DRIVELINE_CONSTRAINT_H
#define ATG_ENGINE_SIM_DRIVELINE_CONSTRAINT_H

#include "scs.h"

class Vehicle;

// Vehicle-side driveline model. Couples the driveline (body 1, after the
// gearbox) to the vehicle body (body 2, the car reflected through the
// current gear ratio).
//
// The driveline is always positively connected to the car - like stock
// Engine Simulator 0.1.14a there is no tire-slip model (no wheelspin); the
// script's friction / weight-transfer inputs are Cosmospeed parameters and
// are not simulated here.
//
// Rigid mode (simulate_flex off): the driveline and the car are locked
// together (velocity constraint, unlimited torque).
//
// Flex mode (simulate_flex on): the coupling torque is a torsional
// spring-damper applied as body torques by DrivelineSpringForce. This
// constraint row then carries no impulse at all, unless the twist reaches
// the flex stop (max_flex with limit_flex), where it locks the joint.
class DrivelineConstraint : public atg_scs::Constraint {
    public:
        DrivelineConstraint();
        virtual ~DrivelineConstraint();

        void initialize(
            atg_scs::RigidBody *driveline,
            atg_scs::RigidBody *vehicleBody,
            Vehicle *vehicle);

        virtual void calculate(Output *output, atg_scs::SystemState *state) override;

        // Integrates the drivetrain twist and applies the spring-damper
        // torque as external body torques (called by DrivelineSpringForce).
        void applySpring(atg_scs::SystemState *system);

        // Resets the accumulated drivetrain twist (called on gear changes).
        void reset() {
            m_twistAngle = 0.0;
            m_locked = false;
        }

        // Current twist of the driveline, in radians.
        double getTwistAngle() const { return m_twistAngle; }

        // Kept for the test harness; there is no tire slip, so always false.
        bool isSlipping() const { return false; }

    protected:
        Vehicle *m_vehicle;

        double m_twistAngle;
        bool m_locked;
};

// Force generator for the drivetrain flex spring (vehicle simulate_flex):
// forwards to the constraint that owns the twist state.
class DrivelineSpringForce : public atg_scs::ForceGenerator {
    public:
        DrivelineSpringForce();
        virtual ~DrivelineSpringForce();

        void initialize(DrivelineConstraint *constraint) {
            m_constraint = constraint;
        }

        virtual void apply(atg_scs::SystemState *system) override;

    protected:
        DrivelineConstraint *m_constraint;
};

#endif /* ATG_ENGINE_SIM_DRIVELINE_CONSTRAINT_H */
