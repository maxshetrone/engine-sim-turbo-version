#ifndef ATG_ENGINE_SIM_SEQUENTIAL_TURBO_NODE_H
#define ATG_ENGINE_SIM_SEQUENTIAL_TURBO_NODE_H

#include "object_reference_node.h"

#include "turbocharger_node.h"

namespace es_script {

    // Script block for sequential twin-turbo engines: a small primary turbo
    // makes boost from low rpm, a bigger secondary is kept pre-spooled and
    // joins in around the transition rpm (smooth hand-off over
    // transition_width while the primary phases down).
    class SequentialTurboNode : public ObjectReferenceNode<SequentialTurboNode> {
    public:
        SequentialTurboNode() { /* void */ }
        virtual ~SequentialTurboNode() { /* void */ }

        bool isEnabled() const { return m_enabled; }

        Turbocharger *generatePrimary() const {
            return (m_primary != nullptr)
                ? m_primary->generateSequential(
                    1, m_transitionRpm, m_transitionWidth, m_preSpool)
                : nullptr;
        }

        Turbocharger *generateSecondary() const {
            return (m_secondary != nullptr)
                ? m_secondary->generateSequential(
                    2, m_transitionRpm, m_transitionWidth, m_preSpool)
                : nullptr;
        }

    protected:
        virtual void registerInputs() override {
            addInput("enabled", &m_enabled);
            addInput("primary", &m_primary, InputTarget::Type::Object);
            addInput("secondary", &m_secondary, InputTarget::Type::Object);
            addInput("transition_rpm", &m_transitionRpm);
            addInput("transition_width", &m_transitionWidth);
            addInput("pre_spool", &m_preSpool);

            ObjectReferenceNode<SequentialTurboNode>::registerInputs();
        }

        virtual void _evaluate() override {
            setOutput(this);
            readAllInputs();
        }

        bool m_enabled = true;
        TurbochargerNode *m_primary = nullptr;
        TurbochargerNode *m_secondary = nullptr;
        double m_transitionRpm = units::rpm(4200.0);
        double m_transitionWidth = units::rpm(1200.0);
        double m_preSpool = 0.2;
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_SEQUENTIAL_TURBO_NODE_H */
