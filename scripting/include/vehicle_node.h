#ifndef ATG_ENGINE_SIM_VEHICLE_NODE_H
#define ATG_ENGINE_SIM_VEHICLE_NODE_H

#include "object_reference_node.h"

#include "engine_sim.h"

namespace es_script {

    class VehicleNode : public ObjectReferenceNode<VehicleNode> {
    public:
        VehicleNode() { /* void */ }
        virtual ~VehicleNode() { /* void */ }

        void generate(Vehicle *vehicle) const
        {
            vehicle->initialize(m_parameters);
        }

    protected:
        virtual void registerInputs() {
            addInput("mass", &m_parameters.mass);
            addInput("drag_coefficient", &m_parameters.dragCoefficient);
            addInput("cross_sectional_area", &m_parameters.crossSectionArea);
            addInput("diff_ratio", &m_parameters.diffRatio);
            addInput("tire_radius", &m_parameters.tireRadius);
            addInput("rolling_resistance", &m_parameters.rollingResistance);

            // Drivetrain flex (vehicle side)
            addInput("stiffness", &m_parameters.stiffness);
            addInput("damping", &m_parameters.damping);
            addInput("max_flex", &m_parameters.maxFlex);
            addInput("limit_flex", &m_parameters.limitFlex);
            addInput("simulate_flex", &m_parameters.simulateFlex);

            // Brakes
            addInput("max_brake_force", &m_parameters.maxBrakeForce);
            addInput("max_brake_torque", &m_parameters.maxBrakeTorque);

            // Tire grip / weight transfer
            addInput("coeff_static_friction", &m_parameters.coeffStaticFriction);
            addInput("coeff_dynamic_friction", &m_parameters.coeffDynamicFriction);
            addInput("wheel_base", &m_parameters.wheelBase);
            addInput("track", &m_parameters.track);
            addInput("center_of_mass", &m_parameters.centerOfMass);
            addInput("weight_transfer_bias", &m_parameters.weightTransferBias);

            // Drivetrain layout (v1.7.0): 0 = rwd (default), 1 = fwd, 2 = awd.
            addInput("drivetrain_layout", &m_drivetrainLayout);

            // Traction control strength (0 = off, 0.5 = half, 1 = full)
            addInput("traction_control", &m_parameters.tractionControl);

            ObjectReferenceNode<VehicleNode>::registerInputs();
        }

        virtual void _evaluate() {           
            setOutput(this);
            // Read inputs
            readAllInputs();

            // Drivetrain layout number -> enum (v1.7.0): 0 rwd, 1 fwd, 2 awd.
            const int layout = (int)(m_drivetrainLayout + 0.5);
            if (layout == 1) {
                m_parameters.driveLayout = Vehicle::DriveLayout::Fwd;
            }
            else if (layout == 2) {
                m_parameters.driveLayout = Vehicle::DriveLayout::Awd;
            }
            else {
                m_parameters.driveLayout = Vehicle::DriveLayout::Rwd;
            }
        }

        Vehicle::Parameters m_parameters;
        double m_drivetrainLayout = 0.0;
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_VEHICLE_NODE_H */
