#ifndef ATG_ENGINE_SIM_TURBOCHARGER_H
#define ATG_ENGINE_SIM_TURBOCHARGER_H

#include "units.h"

#include <limits>
#include <string>

class Turbocharger {
    public:
        struct Parameters {
            bool enabled = true;

            // Turbocharger type options:
            //  - twinScroll: the exhaust pulses are split into two scrolls
            //    (paired cylinders), preserving pulse energy -> earlier boost
            //    onset and faster spool than a single-scroll turbo.
            //  - variableGeometry (VGT): vanes close at low exhaust flow
            //    (small A/R) and open up top -> earliest onset, fastest spool
            //    and a stronger part-throttle boost floor. Takes precedence if
            //    both flags are set.
            bool twinScroll = false;
            bool variableGeometry = false;

            // Belt-driven supercharger mode (script input `supercharger`):
            // 0 = turbocharger (exhaust-driven), 1 = roots, 2 = twin-screw,
            // 3 = centrifugal. Superchargers follow the engine rpm directly:
            // no spool lag, instant response. Roots / twin-screw build boost
            // roughly linearly with rpm, the centrifugal with rpm squared.
            int superchargerType = 0;

            // Supercharger bypass valve: opens between bypassStartRpm and
            // bypassFullRpm and routes the air around the rotor pack, so the
            // boost, belt drag and whine fade out at high rpm. bypassValve is
            // the maximum opening (0 = no bypass valve, 1 = fully bypassed).
            double bypassValve = 0.0;
            double bypassStartRpm = units::rpm(3500.0);
            double bypassFullRpm = units::rpm(5500.0);

            // Electronic boost control (EBC): a solenoid keeps the wastegate
            // shut harder for a faster spool and can trim the boost target per
            // gear (boostGear[g] is the target multiplier in gear g + 1).
            bool boostController = false;
            double boostControllerGain = 1.0;
            double boostControllerResponse = 0.08 * units::sec;
            double boostGear[6] = { 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 };

            double maxBoost = 0.7 * units::bar;
            double spoolStartRpm = units::rpm(2500.0);
            double spoolFullRpm = units::rpm(5500.0);
            double spoolTime = 0.8 * units::sec;
            double decayTime = 0.5 * units::sec;
            double shaftInertia = 1.0;
            double turbineDrive = 3.0;
            double compressorLoad = 0.55;
            double bearingFriction = 0.18;
            double windageFriction = 0.35;
            double wastegateBypass = 0.75;
            double turbineAr = 0.82;

            // Simplified turbo geometry: wheel diameters in mm. These drive a
            // simplified spool model (all neutral at the defaults below):
            //  - bigger turbine wheels  -> more inertia, later onset
            //  - smaller turbine A/R    -> earlier and quicker spool, but the
            //                              top end gets choked (flow capacity)
            //  - bigger compressor wheel -> more inertia (slower spool)
            //  - turbine exducer + A/R and compressor inducer set the flow
            //    capacity that caps the boost target at high rpm
            double compressorInducer = 45.0;
            double compressorExducer = 58.0;
            double turbineInducer = 50.0;
            double turbineExducer = 45.0;

            double wastegateSpring = 0.58;
            double wastegateResponse = 0.055 * units::sec;
            double chargeVolume = 6.0 * units::L;
            double chargePressureResponse = 0.085 * units::sec;
            double intercoolerPressureDrop = 0.045;
            double intercoolerThermalResponse = 4.5 * units::sec;
            double blowOffValve = 0.0;
            double compressorSurgeFlow = 0.16;
            double compressorChokeFlow = 1.08;
            double compressorMapCurvature = 0.72;
            double chargeDuctInertia = 0.14;
            double chargeDuctDamping = 0.28;
            double blowOffValveArea = 1.0;
            double blowOffSpring = 0.08;
            double blowOffRecirculation = 0.0;
            int compressorBladeCount = 12;
            int compressorSplitterCount = 9;
            double portedShroud = 0.20;
            double compressorEfficiency = 0.72;
            double intercoolerEfficiency = 0.65;

            // Supercharger belt drive: multiplier on the parasitic torque the
            // blower takes from the crankshaft (1.0 = realistic, 0.0 = the
            // blower freewheels and costs no power). Only applies to
            // belt-driven superchargers (superchargerType > 0); turbos are
            // driven by exhaust gas and never take crank power.
            double driveLoss = 1.0;
            double whistleVolume = 0.25;
            double surgeVolume = 0.45;
            double compressorWhooshVolume = 0.35;
            double turbineRushVolume = 0.35;
            double bearingVolume = 0.08;
            double bladePassVolume = 0.12;
            double wastegateVolume = 0.15;
            double blowOffVolume = 0.30;

            // Overall audio controls. spoolVolume scales the continuous spool
            // layers (whistle, whoosh, rush, blade pass, bearing), flutterVolume
            // scales the surge/flutter layer (sample or generated), and
            // audioVolume scales everything the turbo emits.
            double audioVolume = 1.0;
            double spoolVolume = 1.0;
            double flutterVolume = 1.0;

            double whistleMinFrequency = 450.0;
            double whistleMaxFrequency = 3600.0;
            double whistlePitchScale = 1.0;
            double surgeFrequency = 15.0;
            double surgeDecayTime = 0.45 * units::sec;
            double maxShaftSpeed = units::rpm(160000.0);
            double wastegateStart = 0.82;
            double ambientPressure = 1.0 * units::atm;
            double ambientTemperature = 298.15;

            // Sound samples (relative to the sound-library folder or to the
            // game's working directory). Empty = use the generated audio.
            std::string surgeSound;
            std::string blowOffSound;

            // Playback speed of the surge sample at full spool (1.0 = normal
            // speed, lower = slower/longer flutter). Interpolates from 1.0 at
            // zero spool.
            double surgeSoundMinSpeed = 0.75;

            // Visual offset from the output crankshaft, in meters.
            // (0, 0) = automatic placement.
            double positionX = 0.0;
            double positionY = 0.0;

            // Cosmetic size multiplier for the on-screen turbo graphic
            // (1.0 = the default 3 inch diameter). Does not affect
            // performance.
            double visualScale = 1.0;

            // Manual exhaust routing (cosmetic, turbochargers only). By
            // default the exhaust pipes connect every cylinder bank's head
            // to the turbine. exhaustX / exhaustY override the pipe's
            // engine end with a fixed point, as an offset from the output
            // crankshaft (same frame as positionX / positionY; both zero =
            // automatic). exhaustAngle is the direction the pipe leaves
            // that point, in radians (0 = +x, like `x * units.deg` in
            // scripts); the default (NaN) means automatic.
            double exhaustX = 0.0;
            double exhaustY = 0.0;
            double exhaustAngle = std::numeric_limits<double>::quiet_NaN();
        };

    public:
        Turbocharger();
        virtual ~Turbocharger();

        void initialize(const Parameters &params);
        void update(double dt, double engineRpm, double throttle, int gear = -1);

        const Parameters &getParameters() const { return m_parameters; }
        bool isEnabled() const { return m_parameters.enabled; }

        // Anti-lag (toggled in the app with [K]): keeps the turbo spooled
        // when off throttle by decaying the spool very slowly.
        void setAntiLag(bool enabled) { m_antiLagActive = enabled; }

        // Spool state, 0.0 = not spooled, 1.0 = full boost
        double getSpool() const { return m_spool; }

        // Supercharger bypass valve opening, 0.0 = closed, 1.0 = fully open
        double getBypass() const { return m_bypass; }

        // Electronic boost control: current per-gear target multiplier
        double getGearTrim() const { return m_gearTrim; }

        // Boost pressure above ambient, in Pa
        double getBoost() const { return m_boost; }

        // Turbo shaft angular velocity in rad/s and the integrated shaft angle
        double getShaftSpeed() const { return m_shaftSpeed; }
        double getShaftRpm() const;
        double getShaftAngle() const { return m_shaftAngle; }

        // Pressure/temperature of the air fed into the intake (after the
        // compressor and intercooler), in Pa and K
        double getCompressorPressure() const;
        double getCompressorTemperature() const;

        // Torque the supercharger's belt takes from the crankshaft (N*m).
        // Zero for turbochargers, and zero when drive loss is disabled.
        double getDriveTorque() const { return m_driveTorque; }

        // Engine displacement (m^3), set by the engine every update. Used to
        // size the supercharger drive loss to the airflow of the engine.
        void setEngineDisplacement(double displacement) {
            m_engineDisplacement = displacement;
        }

    protected:
        Parameters m_parameters;

        double m_spool;
        double m_boost;
        double m_shaftSpeed;
        double m_shaftAngle;
        double m_driveTorque;
        double m_engineDisplacement;
        double m_bypass;
        double m_gearTrim;
        bool m_antiLagActive;
};

#endif /* ATG_ENGINE_SIM_TURBOCHARGER_H */
