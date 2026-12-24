#ifndef ATG_ENGINE_SIM_TURBOCHARGER_NODE_H
#define ATG_ENGINE_SIM_TURBOCHARGER_NODE_H

#include "object_reference_node.h"

#include "engine_sim.h"

namespace es_script {

    class TurbochargerNode : public ObjectReferenceNode<TurbochargerNode> {
    public:
        TurbochargerNode() { /* void */ }
        virtual ~TurbochargerNode() { /* void */ }

        Turbocharger *generate() const {
            Turbocharger *turbocharger = new Turbocharger;

            turbocharger->initialize(buildParameters());
            return turbocharger;
        }

        // Used by the sequential_turbo(...) node: builds this turbocharger
        // with its stage role (1 = primary, 2 = secondary) and the stage
        // hand-off settings filled in.
        Turbocharger *generateSequential(
            int role, double transitionRpm, double transitionWidth,
            double preSpool) const
        {
            Turbocharger *turbocharger = new Turbocharger;

            Turbocharger::Parameters params = buildParameters();
            params.sequentialRole = role;
            params.sequentialTransitionRpm = transitionRpm;
            params.sequentialTransitionWidth = transitionWidth;
            params.sequentialPreSpool = preSpool;

            turbocharger->initialize(params);
            return turbocharger;
        }

        Turbocharger::Parameters buildParameters() const {
            Turbocharger::Parameters params = m_parameters;
            params.superchargerType = 0;
            if (m_superchargerType == "roots") params.superchargerType = 1;
            else if (m_superchargerType == "twin-screw"
                || m_superchargerType == "twin_screw"
                || m_superchargerType == "twinscrew")
                params.superchargerType = 2;
            else if (m_superchargerType == "centrifugal"
                || m_superchargerType == "centri")
                params.superchargerType = 3;

            return params;
        }

        bool isEnabled() const { return m_parameters.enabled; }

    protected:
        virtual void registerInputs() override {
            addInput("enabled", &m_parameters.enabled);
            addInput("twin_scroll", &m_parameters.twinScroll);
            addInput("variable_geometry", &m_parameters.variableGeometry);
            addInput("max_boost", &m_parameters.maxBoost);
            addInput("spool_start_rpm", &m_parameters.spoolStartRpm);
            addInput("spool_full_rpm", &m_parameters.spoolFullRpm);
            addInput("spool_time", &m_parameters.spoolTime);
            addInput("decay_time", &m_parameters.decayTime);
            addInput("shaft_inertia", &m_parameters.shaftInertia);
            addInput("turbine_drive", &m_parameters.turbineDrive);
            addInput("compressor_load", &m_parameters.compressorLoad);
            addInput("bearing_friction", &m_parameters.bearingFriction);
            addInput("windage_friction", &m_parameters.windageFriction);
            addInput("wastegate_bypass", &m_parameters.wastegateBypass);
            addInput("turbine_ar", &m_parameters.turbineAr);
            addInput("compressor_inducer", &m_parameters.compressorInducer);
            addInput("compressor_exducer", &m_parameters.compressorExducer);
            addInput("turbine_inducer", &m_parameters.turbineInducer);
            addInput("turbine_exducer", &m_parameters.turbineExducer);
            addInput("wastegate_spring", &m_parameters.wastegateSpring);
            addInput("wastegate_response", &m_parameters.wastegateResponse);
            addInput("charge_volume", &m_parameters.chargeVolume);
            addInput("charge_pressure_response", &m_parameters.chargePressureResponse);
            addInput("intercooler_pressure_drop", &m_parameters.intercoolerPressureDrop);
            addInput("intercooler_thermal_response", &m_parameters.intercoolerThermalResponse);
            addInput("blow_off_valve", &m_parameters.blowOffValve);
            addInput("compressor_surge_flow", &m_parameters.compressorSurgeFlow);
            addInput("compressor_choke_flow", &m_parameters.compressorChokeFlow);
            addInput("compressor_map_curvature", &m_parameters.compressorMapCurvature);
            addInput("charge_duct_inertia", &m_parameters.chargeDuctInertia);
            addInput("charge_duct_damping", &m_parameters.chargeDuctDamping);
            addInput("blow_off_valve_area", &m_parameters.blowOffValveArea);
            addInput("blow_off_spring", &m_parameters.blowOffSpring);
            addInput("blow_off_recirculation", &m_parameters.blowOffRecirculation);
            addInput("compressor_blade_count", &m_parameters.compressorBladeCount);
            addInput("compressor_splitter_count", &m_parameters.compressorSplitterCount);
            addInput("ported_shroud", &m_parameters.portedShroud);
            addInput("compressor_efficiency", &m_parameters.compressorEfficiency);
            addInput("intercooler_efficiency", &m_parameters.intercoolerEfficiency);
            addInput("boost_controller", &m_parameters.boostController);
            addInput("boost_controller_gain", &m_parameters.boostControllerGain);
            addInput("boost_controller_response", &m_parameters.boostControllerResponse);
            addInput("boost_gear_1", &m_parameters.boostGear[0]);
            addInput("boost_gear_2", &m_parameters.boostGear[1]);
            addInput("boost_gear_3", &m_parameters.boostGear[2]);
            addInput("boost_gear_4", &m_parameters.boostGear[3]);
            addInput("boost_gear_5", &m_parameters.boostGear[4]);
            addInput("boost_gear_6", &m_parameters.boostGear[5]);
            addInput("whistle_volume", &m_parameters.whistleVolume);
            addInput("surge_volume", &m_parameters.surgeVolume);
            addInput("compressor_whoosh_volume", &m_parameters.compressorWhooshVolume);
            addInput("turbine_rush_volume", &m_parameters.turbineRushVolume);
            addInput("bearing_volume", &m_parameters.bearingVolume);
            addInput("blade_pass_volume", &m_parameters.bladePassVolume);
            addInput("wastegate_volume", &m_parameters.wastegateVolume);
            addInput("blow_off_volume", &m_parameters.blowOffVolume);
            addInput("audio_volume", &m_parameters.audioVolume);
            addInput("spool_volume", &m_parameters.spoolVolume);
            addInput("flutter_volume", &m_parameters.flutterVolume);
            addInput("whistle_min_frequency", &m_parameters.whistleMinFrequency);
            addInput("whistle_max_frequency", &m_parameters.whistleMaxFrequency);
            addInput("whistle_pitch_scale", &m_parameters.whistlePitchScale);
            addInput("surge_frequency", &m_parameters.surgeFrequency);
            addInput("surge_decay_time", &m_parameters.surgeDecayTime);
            addInput("max_shaft_speed", &m_parameters.maxShaftSpeed);
            addInput("wastegate_start", &m_parameters.wastegateStart);
            addInput("ambient_pressure", &m_parameters.ambientPressure);
            addInput("ambient_temperature", &m_parameters.ambientTemperature);
            addInput("surge_sound", &m_parameters.surgeSound);
            addInput("surge_sound_min_speed", &m_parameters.surgeSoundMinSpeed);
            addInput("blow_off_sound", &m_parameters.blowOffSound);
            addInput("position_x", &m_parameters.positionX);
            addInput("position_y", &m_parameters.positionY);
            addInput("visual_scale", &m_parameters.visualScale);
            addInput("exhaust_backpressure", &m_parameters.exhaustBackpressure);
            addInput("boost_creep", &m_parameters.boostCreep);
            addInput("creep_start_rpm", &m_parameters.creepStartRpm);
            addInput("external_wastegate", &m_parameters.externalWastegate);
            addInput("surge_threshold", &m_parameters.surgeThreshold);
            addInput("surge_strength", &m_parameters.surgeStrength);
            addInput("intercooler_heat_soak", &m_parameters.intercoolerHeatSoak);
            addInput("intercooler_water_air", &m_parameters.intercoolerWaterAir);

            ObjectReferenceNode<TurbochargerNode>::registerInputs();
        }

        virtual void _evaluate() override {
            setOutput(this);
            readAllInputs();
        }

        Turbocharger::Parameters m_parameters;
        std::string m_superchargerType;
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_TURBOCHARGER_NODE_H */
