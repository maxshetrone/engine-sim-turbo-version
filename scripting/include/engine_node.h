#ifndef ATG_ENGINE_SIM_ENGINE_NODE_H
#define ATG_ENGINE_SIM_ENGINE_NODE_H

#include "object_reference_node.h"

#include "crankshaft_node.h"
#include "cylinder_bank_node.h"
#include "ignition_module_node.h"
#include "engine_context.h"
#include "fuel_node.h"
#include "throttle_nodes.h"
#include "turbocharger_node.h"
#include "twincharged_node.h"
#include "sequential_turbo_node.h"
#include "compound_turbo_node.h"
#include "water_meth_node.h"
#include "nitrous_node.h"

#include "engine_sim.h"

#include <map>
#include <set>

namespace es_script {

    class EngineNode : public ObjectReferenceNode<EngineNode> {
    public:
        EngineNode() { /* void */ }
        virtual ~EngineNode() { /* void */ }

        virtual void buildEngine(Engine *engine) {
            int cylinderCount = 0;
            for (const CylinderBankNode *bank : m_cylinderBanks) {
                cylinderCount += bank->getCylinderCount();
            }

            std::set<ExhaustSystemNode *> exhaustSystems;
            std::set<IntakeNode *> intakes;
            for (const CylinderBankNode *bank : m_cylinderBanks) {
                const int n = bank->getCylinderCount();
                for (int i = 0; i < n; ++i) {
                    exhaustSystems.insert(bank->getCylinder(i).exhaust);
                    intakes.insert(bank->getCylinder(i).intake);
                }
            }

            EngineContext context;
            context.setEngine(engine);

            Engine::Parameters parameters = m_parameters;
            parameters.crankshaftCount = (int)m_crankshafts.size();
            parameters.cylinderBanks = (int)m_cylinderBanks.size();
            parameters.cylinderCount = cylinderCount;
            parameters.exhaustSystemCount = (int)exhaustSystems.size();
            parameters.intakeCount = (int)intakes.size();
            parameters.throttle = m_throttle->generate();
            parameters.turbochargerCount = 0;
            if (m_turbocharger != nullptr
                && parameters.turbochargerCount < Engine::MaxTurbochargers)
            {
                parameters.turbochargers[parameters.turbochargerCount++] =
                    m_turbocharger->generate();
            }
            for (TurbochargerNode *turbocharger : m_turbochargers) {
                if (parameters.turbochargerCount >= Engine::MaxTurbochargers) break;

                parameters.turbochargers[parameters.turbochargerCount++] =
                    turbocharger->generate();
            }
            if (m_supercharger != nullptr
                && parameters.turbochargerCount < Engine::MaxTurbochargers)
            {
                parameters.turbochargers[parameters.turbochargerCount++] =
                    m_supercharger->generate();
            }
            if (m_twincharged != nullptr && m_twincharged->isEnabled()
                && parameters.turbochargerCount + 2 <= Engine::MaxTurbochargers)
            {
                // Twincharged: the belt-driven supercharger is the
                // low-pressure stage feeding the turbocharger in series.
                parameters.turbochargers[parameters.turbochargerCount++] =
                    m_twincharged->generateSupercharger();
                parameters.turbochargers[parameters.turbochargerCount++] =
                    m_twincharged->generateTurbocharger();
                parameters.twincharged = true;
            }
            if (m_sequentialTurbo != nullptr && m_sequentialTurbo->isEnabled()
                && parameters.turbochargerCount + 2 <= Engine::MaxTurbochargers)
            {
                // Sequential twin-turbo: a small primary stage plus a big
                // secondary that joins at the transition rpm.
                parameters.turbochargers[parameters.turbochargerCount++] =
                    m_sequentialTurbo->generatePrimary();
                parameters.turbochargers[parameters.turbochargerCount++] =
                    m_sequentialTurbo->generateSecondary();
            }
            if (m_compoundTurbo != nullptr && m_compoundTurbo->isEnabled()
                && parameters.turbochargerCount + 2 <= Engine::MaxTurbochargers)
            {
                // Compound turbos: low-pressure stage first, then the
                // high-pressure stage (the pressure ratios multiply).
                parameters.turbochargers[parameters.turbochargerCount++] =
                    m_compoundTurbo->generateLowPressure();
                parameters.turbochargers[parameters.turbochargerCount++] =
                    m_compoundTurbo->generateHighPressure();
                parameters.compoundTurbo = true;
            }
            if (m_waterMeth != nullptr && m_waterMeth->isEnabled()) {
                parameters.waterMethEnabled = true;
                parameters.waterMethStartBoost = m_waterMeth->getStartBoost();
                parameters.waterMethFullBoost = m_waterMeth->getFullBoost();
                parameters.waterMethCooling = m_waterMeth->getCooling();
                parameters.waterMethTankCapacity = m_waterMeth->getTankCapacity();
                parameters.waterMethSprayRate = m_waterMeth->getSprayRate();
            }
            if (m_nitrous != nullptr && m_nitrous->isEnabled()) {
                parameters.nitrousEnabled = true;
                parameters.nitrousBottleMass = m_nitrous->getBottleMass();
                parameters.nitrousFlowRate = m_nitrous->getFlowRate();
                parameters.nitrousCooling = m_nitrous->getCooling();
            }
            engine->initialize(parameters);

            {
                int i = 0;
                for (ExhaustSystemNode *exhaust : exhaustSystems) {
                    context.addExhaust(
                        exhaust, engine->getExhaustSystem(i++));
                }
            }

            {
                int i = 0;
                for (IntakeNode *intake : intakes) {
                    context.addIntake(
                        intake, engine->getIntake(i++));
                }
            }

            {
                int i = 0;
                for (const CylinderBankNode *bank : m_cylinderBanks) {
                    context.addHead(bank->getCylinderHead(), engine->getHead(i++));
                }
            }

            for (const CylinderBankNode *bank : m_cylinderBanks) {
                const int n = bank->getCylinderCount();
                for (int i = 0; i < n; ++i) {
                    exhaustSystems.insert(bank->getCylinder(i).exhaust);
                    intakes.insert(bank->getCylinder(i).intake);
                }
            }

            for (int i = 0; i < parameters.crankshaftCount; ++i) {
                m_crankshafts[i]->generate(engine->getCrankshaft(i), &context);
            }

            for (int i = 0; i < parameters.cylinderBanks; ++i) {
                m_cylinderBanks[i]->indexSlaveJournals(&context);
            }

            int cylinderIndex = 0;
            for (int i = 0; i < parameters.cylinderBanks; ++i) {
                m_cylinderBanks[i]->generate(
                    i,
                    cylinderIndex,
                    engine->getCylinderBank(i),
                    engine->getCrankshaft(0),
                    engine,
                    &context);
                cylinderIndex += m_cylinderBanks[i]->getCylinderCount();
            }

            for (int i = 0; i < parameters.cylinderBanks; ++i) {
                m_cylinderBanks[i]->connectRodAssemblies(&context);
            }

            m_ignitionModule->generate(engine, &context);
            
            Function *meanPistonSpeedToTurbulence = new Function;
            meanPistonSpeedToTurbulence->initialize(30, 1);
            for (int i = 0; i < 30; ++i) {
                const double s = (double)i;
                meanPistonSpeedToTurbulence->addSample(s, s * 0.5);
            }

            Fuel *fuel = engine->getFuel();
            m_fuel->generate(fuel, &context);

            CombustionChamber::Parameters ccParams;
            ccParams.CrankcasePressure = units::pressure(1.0, units::atm);
            ccParams.Fuel = fuel;
            ccParams.StartingPressure = units::pressure(1.0, units::atm);
            ccParams.StartingTemperature = units::celcius(25.0);
            ccParams.MeanPistonSpeedToTurbulence = meanPistonSpeedToTurbulence;
            ccParams.HeatTransferCoefficient = m_parameters.heatTransferCoefficient;
            ccParams.BlockTemperature = m_parameters.blockTemperature;

            for (int i = 0; i < engine->getCylinderCount(); ++i) {
                ccParams.Piston = engine->getPiston(i);
                ccParams.Head = engine->getHead(ccParams.Piston->getCylinderBank()->getIndex());
                engine->getChamber(i)->initialize(ccParams);
            }
        }

        void addCrankshaft(CrankshaftNode *crankshaft) {
            m_crankshafts.push_back(crankshaft);
        }

        void addCylinderBank(CylinderBankNode *bank) {
            m_cylinderBanks.push_back(bank);
        }

        int getIgnitionModuleCount() const {
            return m_ignitionModule == nullptr
                ? 0
                : 1;
        }

        void addIgnitionModule(IgnitionModuleNode *ignitionModule) {
            m_ignitionModule = ignitionModule;
        }

        void addTurbocharger(TurbochargerNode *turbocharger) {
            m_turbochargers.push_back(turbocharger);
        }

    protected:
        virtual void registerInputs() {
            addInput("name", &m_parameters.name);
            addInput("starter_torque", &m_parameters.starterTorque);
            addInput("starter_speed", &m_parameters.starterSpeed);
            addInput("dyno_min_speed", &m_parameters.dynoMinSpeed);
            addInput("dyno_max_speed", &m_parameters.dynoMaxSpeed);
            addInput("dyno_hold_step", &m_parameters.dynoHoldStep);
            addInput("redline", &m_parameters.redline);
            addInput("fuel", &m_fuel, InputTarget::Type::Object);
            addInput("throttle", &m_throttle, InputTarget::Type::Object);
            addInput("turbocharger", &m_turbocharger, InputTarget::Type::Object);
            addInput("supercharger", &m_supercharger, InputTarget::Type::Object);
            addInput("twincharged", &m_twincharged, InputTarget::Type::Object);
            addInput("sequential_turbo", &m_sequentialTurbo, InputTarget::Type::Object);
            addInput("compound_turbo", &m_compoundTurbo, InputTarget::Type::Object);
            addInput("water_meth", &m_waterMeth, InputTarget::Type::Object);
            addInput("nitrous", &m_nitrous, InputTarget::Type::Object);
            addInput("simulation_frequency", &m_parameters.initialSimulationFrequency);
            addInput("hf_gain", &m_parameters.initialHighFrequencyGain);
            addInput("jitter", &m_parameters.initialJitter);
            addInput("noise", &m_parameters.initialNoise);
            addInput("pops_volume", &m_parameters.initialPopsVolume);
            addInput("pops_sound", &m_parameters.initialPopsSound);
            addInput("two_step_volume", &m_parameters.initialTwoStepVolume);
            addInput("two_step_sound", &m_parameters.initialTwoStepSound);
            addInput("heat_transfer_coefficient", &m_parameters.heatTransferCoefficient);
            addInput("block_temperature", &m_parameters.blockTemperature);
            addInput("convolution", &m_parameters.convolution);
            addInput("boost_limit", &m_parameters.boostLimit);

            ObjectReferenceNode<EngineNode>::registerInputs();
        }

        virtual void _evaluate() {
            setOutput(this);

            // Read inputs
            readAllInputs();

            // A turbocharger and a supercharger cannot be used on the same
            // engine (yet) - that is twin-charging, which will get its own
            // twincharged(...) block. Mixing them directly is an error.
            const bool hasTurbocharger =
                (m_turbocharger != nullptr && m_turbocharger->isEnabled())
                || !m_turbochargers.empty();
            const bool hasSupercharger =
                (m_supercharger != nullptr && m_supercharger->isEnabled());
            if (hasTurbocharger && hasSupercharger) {
                throwError("This engine uses both turbocharger(...) and "
                    "supercharger(...) - combining a turbocharger and a "
                    "supercharger will use twincharged(...) instead");
            }
        }

        ThrottleNode *m_throttle = nullptr;
        TurbochargerNode *m_turbocharger = nullptr;
        std::vector<TurbochargerNode *> m_turbochargers;
        TurbochargerNode *m_supercharger = nullptr;
        TwinchargedNode *m_twincharged = nullptr;
        SequentialTurboNode *m_sequentialTurbo = nullptr;
        CompoundTurboNode *m_compoundTurbo = nullptr;
        WaterMethNode *m_waterMeth = nullptr;
        NitrousNode *m_nitrous = nullptr;
        IgnitionModuleNode *m_ignitionModule = nullptr;
        FuelNode *m_fuel = nullptr;

        Engine::Parameters m_parameters;
        std::vector<CrankshaftNode *> m_crankshafts;
        std::vector<CylinderBankNode *> m_cylinderBanks;
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_ENGINE_NODE_H */
