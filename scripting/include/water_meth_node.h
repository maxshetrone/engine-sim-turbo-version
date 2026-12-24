#ifndef ATG_ENGINE_SIM_WATER_METH_NODE_H
#define ATG_ENGINE_SIM_WATER_METH_NODE_H

#include "object_reference_node.h"

#include "engine_sim.h"

namespace es_script {

    // Water-methanol injection: a pump sprays a water/meth mix into the
    // charge pipe once the boost passes start_boost (full flow at
    // full_boost). The evaporating mix cools the charge, making it denser
    // (more power), and the tank drains while it sprays.
    class WaterMethNode : public ObjectReferenceNode<WaterMethNode> {
    public:
        WaterMethNode() { /* void */ }
        virtual ~WaterMethNode() { /* void */ }

        bool isEnabled() const { return m_enabled; }
        double getStartBoost() const { return m_startBoost; }
        double getFullBoost() const { return m_fullBoost; }
        double getCooling() const { return m_cooling; }
        double getTankCapacity() const { return m_tankCapacity; }
        double getSprayRate() const { return m_sprayRate; }

    protected:
        virtual void registerInputs() override {
            addInput("enabled", &m_enabled);
            addInput("start_boost", &m_startBoost);
            addInput("full_boost", &m_fullBoost);
            addInput("cooling", &m_cooling);
            addInput("tank_capacity", &m_tankCapacity);
            addInput("spray_rate", &m_sprayRate);

            ObjectReferenceNode<WaterMethNode>::registerInputs();
        }

        virtual void _evaluate() override {
            setOutput(this);
            readAllInputs();
        }

        bool m_enabled = true;
        double m_startBoost = 0.4 * units::bar;
        double m_fullBoost = 0.8 * units::bar;
        double m_cooling = 35.0;                             // K at full flow
        double m_tankCapacity = 4.0 * units::L;
        double m_sprayRate = 0.25 * units::L / units::minute; // full-flow drain
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_WATER_METH_NODE_H */
