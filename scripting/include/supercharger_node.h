#ifndef ATG_ENGINE_SIM_SUPERCHARGER_NODE_H
#define ATG_ENGINE_SIM_SUPERCHARGER_NODE_H

#include "turbocharger_node.h"

namespace es_script {

    // Script node for belt-driven superchargers. Backed by the same
    // Turbocharger class (a supercharger is a forced-induction unit on the
    // same channel) with supercharger-flavoured input names.
    class SuperchargerNode : public TurbochargerNode {
    public:
        SuperchargerNode() { /* void */ }
        virtual ~SuperchargerNode() { /* void */ }

    protected:
        virtual void registerInputs() override {
            addInput("enabled", &m_parameters.enabled);
            addInput("type", &m_superchargerType);
            addInput("max_boost", &m_parameters.maxBoost);
            addInput("boost_start_rpm", &m_parameters.spoolStartRpm);
            addInput("boost_full_rpm", &m_parameters.spoolFullRpm);
            addInput("compressor_efficiency", &m_parameters.compressorEfficiency);
            addInput("intercooler_efficiency", &m_parameters.intercoolerEfficiency);
            addInput("drive_loss", &m_parameters.driveLoss);
            addInput("bypass_valve", &m_parameters.bypassValve);
            addInput("bypass_start_rpm", &m_parameters.bypassStartRpm);
            addInput("bypass_full_rpm", &m_parameters.bypassFullRpm);
            addInput("compressor_inducer", &m_parameters.compressorInducer);
            addInput("compressor_exducer", &m_parameters.compressorExducer);
            addInput("compressor_blade_count", &m_parameters.compressorBladeCount);
            addInput("whistle_volume", &m_parameters.whistleVolume);
            addInput("whistle_min_frequency", &m_parameters.whistleMinFrequency);
            addInput("whistle_max_frequency", &m_parameters.whistleMaxFrequency);
            addInput("whistle_pitch_scale", &m_parameters.whistlePitchScale);
            addInput("blow_off_volume", &m_parameters.blowOffVolume);
            addInput("audio_volume", &m_parameters.audioVolume);
            addInput("spool_volume", &m_parameters.spoolVolume);
            addInput("blow_off_sound", &m_parameters.blowOffSound);
            addInput("position_x", &m_parameters.positionX);
            addInput("position_y", &m_parameters.positionY);
            addInput("visual_scale", &m_parameters.visualScale);

            ObjectReferenceNode<TurbochargerNode>::registerInputs();
        }
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_SUPERCHARGER_NODE_H */
