#ifndef ATG_ENGINE_SIM_ENGINE_H
#define ATG_ENGINE_SIM_ENGINE_H

#include "part.h"

#include "piston.h"
#include "connecting_rod.h"
#include "crankshaft.h"
#include "cylinder_bank.h"
#include "cylinder_head.h"
#include "exhaust_system.h"
#include "ignition_module.h"
#include "intake.h"
#include "combustion_chamber.h"
#include "units.h"
#include "throttle.h"

#include <string>

class Simulator;
class Vehicle;
class Transmission;
class Turbocharger;
class Engine : public Part {
    public:
        static constexpr int MaxTurbochargers = 8;

        struct Parameters {
            int cylinderBanks;
            int cylinderCount;
            int crankshaftCount;
            int exhaustSystemCount;
            int intakeCount;

            std::string name;

            double starterTorque = units::torque(90.0, units::ft_lb);
            double starterSpeed = units::rpm(200);
            double redline = units::rpm(6500);
            double dynoMinSpeed = units::rpm(1000);
            double dynoMaxSpeed = units::rpm(6500);
            double dynoHoldStep = units::rpm(100);

            Throttle *throttle;
            Turbocharger *turbochargers[MaxTurbochargers] = {};
            int turbochargerCount = 0;

            // Twincharging (twincharged(...)): the belt-driven supercharger
            // and the turbocharger are compounded in series, so their
            // pressure ratios multiply instead of their boosts adding.
            bool twincharged = false;

            // Compound turbos (compound_turbo(...)): two turbochargers in
            // series - the low-pressure stage feeds the high-pressure stage,
            // so their pressure ratios multiply as well.
            bool compoundTurbo = false;

            double initialSimulationFrequency;
            double initialHighFrequencyGain;
            double initialNoise;
            double initialJitter;
            double initialPopsVolume = 1.0;
            std::string initialPopsSound; // custom pops wav ("" = procedural)
            double initialTwoStepVolume = 1.0;
            std::string initialTwoStepSound; // 2-step loop wav ("" = silent)

            // Engine thermal model: combustion chamber wall heat transfer
            // coefficient (W/m^2/K) and the wall (block) temperature (K).
            double heatTransferCoefficient = 100.0;
            double blockTemperature = units::celcius(90.0);

            // Audio: impulse-response convolution amount for the exhaust
            // signal (1.0 = the default mix, 0.0 = dry).
            double convolution = 1.0;

            // Water-methanol injection (water_meth(...) node): sprays above
            // waterMethStartBoost (full flow at waterMethFullBoost), cools
            // the charge by up to waterMethCooling K and drains the tank at
            // waterMethSprayRate (volume per second) while spraying.
            bool waterMethEnabled = false;
            double waterMethStartBoost = 0.4 * units::bar;
            double waterMethFullBoost = 0.8 * units::bar;
            double waterMethCooling = 35.0;
            double waterMethTankCapacity = 4.0 * units::L;
            double waterMethSprayRate = 0.25 * units::L / units::minute;

            // Consequences pack: overboost protection. Boost above this (Pa
            // above ambient) makes the ECU cut spark until the boost drops
            // back (10% hysteresis). 0 = no boost limit.
            double boostLimit = 0.0;

            // Nitrous oxide shot (nitrous(...) node): wet N2O injection.
            bool nitrousEnabled = false;
            double nitrousBottleMass = 4.5;   // kg of N2O
            double nitrousFlowRate = 0.045;   // kg/s at full flow
            double nitrousCooling = 30.0;     // K of charge cooling at full flow
        };

    public:
        Engine();
        virtual ~Engine();

        void initialize(const Parameters &params);
        virtual void destroy();

        std::string getName() const { return m_name; }

        virtual Crankshaft *getOutputCrankshaft() const;
        virtual void setSpeedControl(double s);
        virtual double getSpeedControl();
        virtual void setThrottle(double throttle);
        virtual double getThrottle() const;
        virtual double getThrottlePlateAngle() const;
        virtual void calculateDisplacement();
        double getDisplacement() const { return m_displacement; }
        virtual double getIntakeFlowRate() const;
        virtual void update(double dt);

        virtual double getManifoldPressure() const;
        virtual double getIntakeAfr() const;
        virtual double getExhaustO2() const;
        virtual double getRpm() const;
        virtual double getSpeed() const;
        virtual bool isSpinningCw() const;

        virtual void resetFuelConsumption();
        virtual double getTotalFuelMassConsumed() const;
        double getTotalVolumeFuelConsumed() const;

        inline double getStarterTorque() const { return m_starterTorque; }
        inline double getStarterSpeed() const { return m_starterSpeed; }
        inline double getRedline() const { return m_redline; }
        inline double getDynoMinSpeed() const { return m_dynoMinSpeed; }
        inline double getDynoMaxSpeed() const { return m_dynoMaxSpeed; }
        inline double getDynoHoldStep() const { return m_dynoHoldStep; }

        int getCylinderBankCount() const { return m_cylinderBankCount; }
        int getCylinderCount() const { return m_cylinderCount; }
        int getCrankshaftCount() const { return m_crankshaftCount; }
        int getExhaustSystemCount() const { return m_exhaustSystemCount; }
        int getIntakeCount() const { return m_intakeCount; }
        int getMaxDepth() const;

        Crankshaft *getCrankshaft(int i) const { return &m_crankshafts[i]; }
        CylinderBank *getCylinderBank(int i) const { return &m_cylinderBanks[i]; }
        CylinderHead *getHead(int i) const { return &m_heads[i]; }
        Piston *getPiston(int i) const { return &m_pistons[i]; }
        ConnectingRod *getConnectingRod(int i) const { return &m_connectingRods[i]; }
        IgnitionModule *getIgnitionModule() { return &m_ignitionModule; }

        // Anti-lag ([K] toggle): keep the turbochargers spooled off throttle.
        bool m_antiLag = false;

        // Consequences pack (knock + overboost protection). The app's [J]
        // toggle turns the whole pack off, for tuning without the cuts.
        double getBoostLimit() const { return m_boostLimit; }
        bool isOverboostCut() const { return m_overboostCut; }
        bool isKnocking() const { return m_knocking; }
        double getKnockLevel() const { return m_knockLevel; }
        void setConsequencesEnabled(bool enabled) {
            m_consequencesEnabled = enabled;
        }
        bool getConsequencesEnabled() const { return m_consequencesEnabled; }

        // Traction control: spark cut [0, 1] applied by the simulator while
        // the tires are spinning (0 = none, 1 = all sparks dropped). The
        // throttle plate is not touched - full throttle stays full throttle.
        void setTractionCut(double cut) { m_tractionCut = cut; }
        double getTractionCut() const { return m_tractionCut; }

        // Exhaust cutout ([O] toggle in the app): bypasses the mufflers -
        // louder exhaust and a bit more flow.
        void setExhaustCutout(bool cutout);
        bool getExhaustCutout() const { return m_exhaustCutout; }

        // Intercooler sprayer ([I] toggle in the app).
        void setIntercoolerSpray(bool spray);
        bool getIntercoolerSpray() const { return m_intercoolerSpray; }

        // Nitrous oxide shot ([N6] arms, hold [N7] to spray in the app).
        void setNitrousFiring(bool firing) { m_nitrousFiring = firing; }
        bool hasNitrous() const { return m_nitrousEnabled; }
        bool isNitrousFiring() const { return m_nitrousFlow > 0.0; }
        double getNitrousRemaining() const { return m_nitrousRemaining; }
        double getNitrousCapacity() const { return m_nitrousBottleMass; }

        ExhaustSystem *getExhaustSystem(int i) const { return &m_exhaustSystems[i]; }
        Intake *getIntake(int i) const { return &m_intakes[i]; }
        CombustionChamber *getChamber(int i) const { return &m_combustionChambers[i]; }
        Fuel *getFuel() { return &m_fuel; }

        int getTurbochargerCount() const { return m_turbochargerCount; }
        Turbocharger *getTurbocharger(int i) const {
            return (i >= 0 && i < m_turbochargerCount) ? m_turbochargers[i] : nullptr;
        }
        Turbocharger *getTurbocharger() const { return getTurbocharger(0); }

        // Total torque the belt-driven superchargers take from the output
        // crankshaft (N*m). Zero when there are no superchargers.
        double getTurboDriveTorque() const;

        // Current transmission gear (-1 = neutral), fed to the turbochargers
        // for electronic boost control (boost-by-gear).
        void setGear(int gear) { m_gear = gear; }
        int getGear() const { return m_gear; }

        bool isTwincharged() const { return m_twincharged; }
        bool isCompoundTurbo() const { return m_compoundTurbo; }

        double getSimulationFrequency() const { return m_initialSimulationFrequency; }
        double getInitialHighFrequencyGain() const { return m_initialHighFrequencyGain; }
        double getInitialNoise() const { return m_initialNoise; }
        double getInitialJitter() const { return m_initialJitter; }
        double getInitialPopsVolume() const { return m_initialPopsVolume; }
        std::string getInitialPopsSound() const { return m_initialPopsSound; }
        double getInitialTwoStepVolume() const { return m_initialTwoStepVolume; }
        std::string getInitialTwoStepSound() const { return m_initialTwoStepSound; }

        double getHeatTransferCoefficient() const { return m_heatTransferCoefficient; }
        double getBlockTemperature() const { return m_blockTemperature; }
        double getConvolution() const { return m_convolution; }

        // Water-methanol injection state: volume left in the tank (m^3) and
        // the current spray flow (0..1 of full flow).
        double getWaterMethRemaining() const { return m_waterMethRemaining; }
        double getWaterMethFlow() const { return m_waterMethFlow; }
        bool hasWaterMeth() const { return m_waterMethEnabled; }

        virtual Simulator *createSimulator(Vehicle *vehicle, Transmission *transmission);

    protected:
        void updateTurbochargers(double dt);

    protected:
        std::string m_name;

        Crankshaft *m_crankshafts;
        int m_crankshaftCount;

        CylinderBank *m_cylinderBanks;
        CylinderHead *m_heads;
        int m_cylinderBankCount;

        Piston *m_pistons;
        ConnectingRod *m_connectingRods;
        CombustionChamber *m_combustionChambers;
        int m_cylinderCount;

        double m_starterTorque;
        double m_starterSpeed;
        double m_redline;
        double m_dynoMinSpeed;
        double m_dynoMaxSpeed;
        double m_dynoHoldStep;

        double m_initialSimulationFrequency;
        double m_initialHighFrequencyGain;
        double m_initialNoise;
        double m_initialJitter;
        double m_initialPopsVolume;
        std::string m_initialPopsSound;
        double m_initialTwoStepVolume;
        std::string m_initialTwoStepSound;
        double m_heatTransferCoefficient;
        double m_blockTemperature;
        double m_convolution;

        bool m_waterMethEnabled;
        double m_waterMethStartBoost;
        double m_waterMethFullBoost;
        double m_waterMethCooling;
        double m_waterMethTankCapacity;
        double m_waterMethSprayRate;
        double m_waterMethRemaining;
        double m_waterMethFlow;

        ExhaustSystem *m_exhaustSystems;
        int m_exhaustSystemCount;

        Intake *m_intakes;
        int m_intakeCount;

        IgnitionModule m_ignitionModule;
        Fuel m_fuel;

        Throttle *m_throttle;
        Turbocharger *m_turbochargers[MaxTurbochargers];
        int m_turbochargerCount;
        int m_gear = -1;
        bool m_twincharged = false;
        bool m_compoundTurbo = false;
        bool m_exhaustCutout = false;

        double m_boostLimit = 0.0;
        bool m_consequencesEnabled = true;
        bool m_overboostCut = false;
        bool m_knocking = false;
        double m_knockLevel = 0.0;
        double m_tractionCut = 0.0;
        bool m_intercoolerSpray = false;

        bool m_nitrousEnabled = false;
        double m_nitrousBottleMass = 4.5;
        double m_nitrousFlowRate = 0.045;
        double m_nitrousCooling = 30.0;
        double m_nitrousRemaining = 0.0;
        bool m_nitrousFiring = false;
        double m_nitrousFlow = 0.0;   // kg/s actually flowing this update

        double m_throttleValue;
        double m_displacement;
};

#endif /* ATG_ENGINE_SIM_ENGINE_H */
