#ifndef ATG_ENGINE_SIM_VEHICLE_H
#define ATG_ENGINE_SIM_VEHICLE_H

#include "scs.h"
#include "units.h"

class Vehicle {
    public:
        // v1.7.0: drivetrain layout. Rwd drives the rear axle (acceleration
        // loads it), Fwd the front axle (acceleration unloads it, static
        // share ~0.62), Awd drives every wheel (the whole weight grips).
        enum class DriveLayout { Rwd = 0, Fwd = 1, Awd = 2 };

        struct Parameters {
            // Defaults match the vehicle(...) script inputs, so the fallback
            // vehicle (scripts without a vehicle block) is fully defined.
            double mass = 1000.0 * units::kg;
            double dragCoefficient = 0.25;
            double crossSectionArea =
                units::distance(72.0, units::inch) * units::distance(72.0, units::inch);
            double diffRatio = 3.42;
            double tireRadius = units::distance(10.0, units::inch);
            double rollingResistance = 2000.0;

            // Drivetrain flex (vehicle side): torsional spring-damper between
            // the driveline and the car body.
            double stiffness = units::torque(50.0, units::ft_lb) / units::deg;
            double damping = 1.0;
            double maxFlex = units::angle(30.0, units::deg);
            bool limitFlex = true;
            bool simulateFlex = false;

            // Brakes (wheel torque and wheel force capacities).
            double maxBrakeForce = 5000.0 * units::N;
            double maxBrakeTorque = units::torque(600.0, units::ft_lb);

            // Tire grip model.
            double coeffStaticFriction = 0.7;
            double coeffDynamicFriction = 0.7 * 0.7;
            double wheelBase = units::distance(70.0, units::inch);
            double track = units::distance(60.0, units::inch);
            double centerOfMass = units::distance(3.0, units::inch);
            // Static share of the weight on the driven axle. 0 = auto by the
            // drivetrain layout (RWD 1.0, FWD 0.62, AWD 1.0).
            double weightTransferBias = 0.0;
            DriveLayout driveLayout = DriveLayout::Rwd;

            // Traction control strength (0 = off, 0.5 = half, 1 = full):
            // when the tires spin, the simulator drops this fraction of the
            // sparks (torque cut, the throttle is left alone - see
            // PistonEngineSimulator::updateDriverAssists).
            double tractionControl = 0.0;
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
        inline DriveLayout getDriveLayout() const { return m_driveLayout; }

        // Brake pedal input in [0, 1].
        void setBrake(double brake);
        inline double getBrake() const { return m_brake; }

        // Traction control strength (0..1): 0.5 = half, 1 = full.
        void setTractionControl(double tc) { m_tractionControl = tc; }
        inline double getTractionControl() const { return m_tractionControl; }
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
        DriveLayout m_driveLayout;

        double m_brake;
        double m_tractionControl = 0.0;
};

#endif /* ATG_ENGINE_SIM_VEHICLE_H */
