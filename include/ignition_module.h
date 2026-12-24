#ifndef ATG_ENGINE_SIM_IGNITION_MODULE_H
#define ATG_ENGINE_SIM_IGNITION_MODULE_H

#include "part.h"

#include "crankshaft.h"
#include "function.h"
#include "units.h"

class IgnitionModule : public Part {
    public:
        struct Parameters {
            int cylinderCount;
            Crankshaft *crankshaft;
            Function *timingCurve;
            double revLimit = units::rpm(6000.0);
            double limiterDuration = 0.5 * units::sec;
            double twoStepRpm = units::rpm(4000.0); // 2-step launch rev limit
        };

        struct SparkPlug {
            double angle = 0;
            bool ignitionEvent = false;
            bool enabled = false;
        };

    public:
        IgnitionModule();
        virtual ~IgnitionModule();

        virtual void destroy();

        void initialize(const Parameters &params);
        void setFiringOrder(int cylinderIndex, double angle);
        void reset();
        void update(double dt);

        bool getIgnitionEvent(int index) const;
        void resetIgnitionEvents();

        double getTimingAdvance();

        bool m_enabled;

        // 2-step launch limiter (toggled in the app with [L]): when active the
        // rev limiter cuts in at twoStepRpm instead of the normal rev limit.
        bool m_twoStepActive = false;

        // Consequences pack cuts (set by the engine every update):
        // m_boostCut = overboost protection is cutting spark (all sparks),
        // m_knockCut = fraction (0..1) of sparks dropped because of knock.
        bool m_boostCut = false;
        double m_knockCut = 0.0;

        // Traction control (set by the engine every update): fraction
        // (0..1) of sparks dropped while the tires spin. Cuts power without
        // touching the throttle plate.
        double m_tractionCut = 0.0;

        double getTwoStepRpm() const { return m_twoStepRpm; }
        void setTwoStepRpm(double rpm) { m_twoStepRpm = rpm; }

    protected:
        SparkPlug *getPlug(int i);

        Function *m_timingCurve;
        SparkPlug *m_plugs;
        Crankshaft *m_crankshaft;
        int m_cylinderCount;

        double m_lastCrankshaftAngle;
        double m_revLimit;
        double m_revLimitTimer;
        double m_limiterDuration;
        double m_twoStepRpm;
        int m_sparkCounter = 0;
};

#endif /* ATG_ENGINE_SIM_IGNITION_MODULE_H */
