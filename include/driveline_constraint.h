#ifndef ATG_ENGINE_SIM_DRIVELINE_CONSTRAINT_H
#define ATG_ENGINE_SIM_DRIVELINE_CONSTRAINT_H

#include "scs.h"

class Vehicle;

// Vehicle-side driveline model. Couples the driveline (body 1, after the
// gearbox) to the vehicle body (body 2, the car reflected through the
// current gear ratio).
//
// Tire grip: the coupling torque is limited to what the tires can put down,
// mu * m * g * f (f = sqrt(I / m), the effective radius of the reflected
// car), using the vehicle's coeff_static_friction while gripped and
// coeff_dynamic_friction while the tires are spinning. When the engine
// pushes harder than that, the driveline breaks traction (wheelspin) and the
// car accelerates on the dynamic grip only. The simulator's traction control
// (vehicle traction_control) reacts to isSlipping().
//
// Rigid mode (simulate_flex off): the driveline and the car are locked
// together (velocity constraint) up to the tire grip limit.
//
// Flex mode (simulate_flex on): the coupling torque is a torsional
// spring-damper applied as body torques by DrivelineSpringForce; applySpring
// clamps that torque to the same grip limit. This constraint row then
// carries no impulse at all, unless the twist reaches the flex stop
// (max_flex with limit_flex), where it locks the joint.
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
            m_slipping = false;
            m_slipSpeed = 0.0;
        }

        // Current twist of the driveline, in radians.
        double getTwistAngle() const { return m_twistAngle; }

        // True while the tires are spinning (the coupling is at the grip
        // limit and the driveline is turning faster than the car).
        bool isSlipping() const { return m_slipping; }

        // The tire grip torque limit currently applied, in the driveline
        // frame (N*m); DBL_MAX when no limit applies (no vehicle / neutral).
        double getGripTorque() const { return m_gripTorque; }

        // Slip speed of the tires: driveline minus car angular velocity, in
        // the driveline frame (rad/s). > 0 while the wheels spin. Used by the
        // simulator's traction control to size the torque cut.
        double getSlipSpeed() const { return m_slipSpeed; }

    protected:
        // Tire grip torque limit in the driveline frame. Returns DBL_MAX
        // when the vehicle body has no valid reflected inertia (e.g. in
        // neutral before a gear was ever engaged). With a system state the
        // normal load includes longitudinal weight transfer, by drivetrain
        // layout (v1.7.0: rwd / fwd / awd):
        //   rwd: N / (m g) = bias + (center_of_mass / wheel_base) * a/g
        //   fwd: N / (m g) = bias - (center_of_mass / wheel_base) * a/g
        //   awd: N / (m g) = 1 (every wheel is driven)
        // (bias = weight_transfer_bias, the share of the weight on the driven
        // axle at rest: 0 = auto -> 1.0 for rwd/awd, 0.62 for fwd;
        // center_of_mass = CG height).
        double computeGripTorque(
            bool slipping,
            const atg_scs::SystemState *state = nullptr) const;

        Vehicle *m_vehicle;

        double m_twistAngle;
        bool m_locked;
        bool m_slipping;
        double m_gripTorque;
        double m_slipSpeed = 0.0;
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
