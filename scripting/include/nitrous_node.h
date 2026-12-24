#ifndef ATG_ENGINE_SIM_NITROUS_NODE_H
#define ATG_ENGINE_SIM_NITROUS_NODE_H

#include "object_reference_node.h"

#include "engine_sim.h"

namespace es_script {

    // Nitrous oxide injection: a wet N2O shot into the intake. While the
    // shot is fired ([N6] arms it, hold [N7] to spray) the bottle drains at
    // flow_rate, the gas (N2O -> 50% O2 / 50% N2) adds an oxygen-rich
    // stoichiometric charge (more fuel burns = more power) and cools the
    // charge by up to `cooling` K. v1.5.0.
    class NitrousNode : public ObjectReferenceNode<NitrousNode> {
    public:
        NitrousNode() { /* void */ }
        virtual ~NitrousNode() { /* void */ }

        bool isEnabled() const { return m_enabled; }
        double getBottleMass() const { return m_bottleMass; }
        double getFlowRate() const { return m_flowRate; }
        double getCooling() const { return m_cooling; }

    protected:
        virtual void registerInputs() override {
            addInput("enabled", &m_enabled);
            addInput("bottle_mass", &m_bottleMass);
            addInput("flow_rate", &m_flowRate);
            addInput("cooling", &m_cooling);

            ObjectReferenceNode<NitrousNode>::registerInputs();
        }

        virtual void _evaluate() override {
            setOutput(this);
            readAllInputs();
        }

        bool m_enabled = true;
        double m_bottleMass = 4.5;   // kg of N2O in the bottle
        double m_flowRate = 0.045;   // kg/s at full flow (~a 100 shot)
        double m_cooling = 30.0;     // K of charge cooling at full flow
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_NITROUS_NODE_H */