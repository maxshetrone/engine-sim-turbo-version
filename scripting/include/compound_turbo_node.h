#ifndef ATG_ENGINE_SIM_COMPOUND_TURBO_NODE_H
#define ATG_ENGINE_SIM_COMPOUND_TURBO_NODE_H

#include "object_reference_node.h"

#include "turbocharger_node.h"

namespace es_script {

    // Script block for compound turbochargers: two turbos in series (the
    // low-pressure turbo feeds the high-pressure turbo). The pressure and
    // temperature ratios of the two stages multiply, just like twincharging
    // but with two exhaust-driven stages.
    class CompoundTurboNode : public ObjectReferenceNode<CompoundTurboNode> {
    public:
        CompoundTurboNode() { /* void */ }
        virtual ~CompoundTurboNode() { /* void */ }

        bool isEnabled() const { return m_enabled; }

        Turbocharger *generateLowPressure() const {
            return (m_lowPressure != nullptr)
                ? m_lowPressure->generate()
                : nullptr;
        }

        Turbocharger *generateHighPressure() const {
            return (m_highPressure != nullptr)
                ? m_highPressure->generate()
                : nullptr;
        }

    protected:
        virtual void registerInputs() override {
            addInput("enabled", &m_enabled);
            addInput("low_pressure", &m_lowPressure, InputTarget::Type::Object);
            addInput("high_pressure", &m_highPressure, InputTarget::Type::Object);

            ObjectReferenceNode<CompoundTurboNode>::registerInputs();
        }

        virtual void _evaluate() override {
            setOutput(this);
            readAllInputs();
        }

        bool m_enabled = true;
        TurbochargerNode *m_lowPressure = nullptr;
        TurbochargerNode *m_highPressure = nullptr;
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_COMPOUND_TURBO_NODE_H */
