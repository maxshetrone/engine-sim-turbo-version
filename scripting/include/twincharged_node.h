#ifndef ATG_ENGINE_SIM_TWINCHARGED_NODE_H
#define ATG_ENGINE_SIM_TWINCHARGED_NODE_H

#include "object_reference_node.h"

#include "turbocharger_node.h"

namespace es_script {

    // Script block for twincharged engines: a belt-driven supercharger and a
    // turbocharger compounded in series (the blower feeds the turbo). The
    // engine generates the supercharger first and the turbocharger second and
    // sets the twincharged compounding flag.
    class TwinchargedNode : public ObjectReferenceNode<TwinchargedNode> {
    public:
        TwinchargedNode() { /* void */ }
        virtual ~TwinchargedNode() { /* void */ }

        bool isEnabled() const { return m_enabled; }

        Turbocharger *generateSupercharger() const {
            return (m_supercharger != nullptr)
                ? m_supercharger->generate()
                : nullptr;
        }

        Turbocharger *generateTurbocharger() const {
            return (m_turbocharger != nullptr)
                ? m_turbocharger->generate()
                : nullptr;
        }

    protected:
        virtual void registerInputs() override {
            addInput("enabled", &m_enabled);
            addInput("supercharger", &m_supercharger, InputTarget::Type::Object);
            addInput("turbocharger", &m_turbocharger, InputTarget::Type::Object);

            ObjectReferenceNode<TwinchargedNode>::registerInputs();
        }

        virtual void _evaluate() override {
            setOutput(this);
            readAllInputs();
        }

        bool m_enabled = true;
        TurbochargerNode *m_supercharger = nullptr;
        TurbochargerNode *m_turbocharger = nullptr;
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_TWINCHARGED_NODE_H */
