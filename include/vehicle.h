#ifndef ATG_ENGINE_SIM_VEHICLE_H
#define ATG_ENGINE_SIM_VEHICLE_H

#include "scs.h"

class Vehicle {
    public:
        struct Parameters {
            double mass;
            double dragCoefficient;
            double crossSectionArea;
            double diffRatio;
            double tireRadius;
            double rollingResistance;

            // Drivetrain flex (vehicle side): torsional spring-damper between
            // the driveline and the car body.
            double stiffness;
            double damping;
            double maxFlex;
            bool limitFlex;
            bool simulateFlex;

            // Brakes (wheel torque and wheel force capacities).
            double maxBrakeForce;
            double maxBrakeTorque;

            // Tire grip model.
            double coeffStaticFriction;
            double coeffDynamicFriction;
            double wheelBase;
            double track;
            double centerOfMass;
            double weightTransferBias;
        };

    public:
        Vehicle();
        ~Vehicle();

        void initialize(const Parameters &params);
        void update(double dt);
        void addToSystem(atg_scs::RigidBodySystem *system, atg_scs::RigidBody *rotatingMass);
        inline double getMass() const { return m_mass; }
        inline double getRollingResistance() const { return m_rollingResistance; }
        inline double getDragCoefficient() const { return m_dragCoefficient; }
        inline double getCrossSectionArea() const { return m_crossSectionArea; }
        inline double getDiffRatio() const { return m_diffRatio; }
        inline double getTireRadius() const { return m_tireRadius; }

        inline double getStiffness() const { return m_stiffness; }
        inline double getDamping() const { return m_damping; }
        inline double getMaxFlex() const { return m_maxFlex; }
        inline bool getLimitFlex() const { return m_limitFlex; }
        inline bool getSimulateFlex() const { return m_simulateFlex; }

        inline double getCoeffStaticFriction() const { return m_coeffStaticFriction; }
        inline double getCoeffDynamicFriction() const { return m_coeffDynamicFriction; }
        inline double getWheelBase() const { return m_wheelBase; }
        inline double getTrack() const { return m_track; }
        inline double getCenterOfMass() const { return m_centerOfMass; }
        inline double getWeightTransferBias() const { return m_weightTransferBias; }

        // Brake pedal input in [0, 1].
        void setBrake(double brake);
        inline double getBrake() const { return m_brake; }
        inline double getMaxBrakeForce() const { return m_maxBrakeForce; }
        inline double getMaxBrakeTorque() const { return m_maxBrakeTorque; }

        // Braking force applied at the tires (N): limited both by the brake
        // force capacity and the brake torque capacity.
        double getBrakeForce() const;
        double getSpeed() const;
        inline double getTravelledDistance() const { return m_travelledDistance; }
        inline void resetTravelledDistance() { m_travelledDistance = 0; }
        double linearForceToVirtualTorque(double force) const;

    protected:
        atg_scs::RigidBody *m_rotatingMass;

        double m_mass;
        double m_dragCoefficient;
        double m_crossSectionArea;
        double m_diffRatio;
        double m_tireRadius;
        double m_travelledDistance;
        double m_rollingResistance;

        double m_stiffness;
        double m_damping;
        double m_maxFlex;
        bool m_limitFlex;
        bool m_simulateFlex;

        double m_maxBrakeForce;
        double m_maxBrakeTorque;

        double m_coeffStaticFriction;
        double m_coeffDynamicFriction;
        double m_wheelBase;
        double m_track;
        double m_centerOfMass;
        double m_weightTransferBias;

        double m_brake;
};

#endif /* ATG_ENGINE_SIM_VEHICLE_H */
