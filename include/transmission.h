#ifndef ATG_ENGINE_SIM_TRANSMISSION_H
#define ATG_ENGINE_SIM_TRANSMISSION_H

#include "vehicle.h"
#include "engine.h"
#include "scs.h"
#include "flex_clutch_constraint.h"
#include "driveline_constraint.h"
#include "units.h"

class Transmission {
    public:
        struct Parameters {
            int GearCount;
            const double *GearRatios;
            double MaxClutchTorque;

            // Flexible clutch model (simulate_flex): the clutch becomes a
            // torsional spring-damper (clutch_stiffness / clutch_damping)
            // instead of a rigid coupling. maxClutchFlex caps the twist
            // angle (limit_clutch_flex = false allows unlimited twist).
            double MaxClutchFlex = 5.0 * units::deg;
            bool LimitClutchFlex = true;
            double ClutchStiffness =
                units::torque(100.0, units::ft_lb) / units::deg;
            double ClutchDamping = 1.0;
            bool SimulateFlex = false;
        };

    public:
        Transmission();
        ~Transmission();

        void initialize(const Parameters &params);
        void update(double dt);
        void addToSystem(
            atg_scs::RigidBodySystem *system,
            atg_scs::RigidBody *drivelineMass,
            atg_scs::RigidBody *vehicleMass,
            Vehicle *vehicle,
            Engine *engine);
        void changeGear(int newGear);

        // The constraint linking the driveline to the car (reset on shifts).
        void setDrivelineConstraint(DrivelineConstraint *constraint) {
            m_drivelineConstraint = constraint;
        }
        inline int getGear() const { return m_gear; }
        inline void setClutchPressure(double pressure) { m_clutchPressure = pressure; }
        inline double getClutchPressure() const { return m_clutchPressure; }

        // Twist angle of the flexible clutch disc (radians, 0 when the rigid
        // clutch model is active).
        double getClutchFlexAngle() const {
            return m_flexClutchConstraint.getTwistAngle();
        }

    protected:
        atg_scs::ClutchConstraint m_clutchConstraint;
        FlexClutchConstraint m_flexClutchConstraint;
        DrivelineConstraint *m_drivelineConstraint;
        atg_scs::RigidBody *m_drivelineMass;
        atg_scs::RigidBody *m_vehicleMass;
        Vehicle *m_vehicle;

        int m_gear;
        int m_newGear;
        int m_gearCount;
        double *m_gearRatios;
        double m_maxClutchTorque;
        double m_clutchPressure;

        double m_maxClutchFlex;
        bool m_limitClutchFlex;
        double m_clutchStiffness;
        double m_clutchDamping;
        bool m_simulateFlex;
};

#endif /* ATG_ENGINE_SIM_TRANSMISSION_H */
