#ifndef ATG_ENGINE_SIM_TURBOCHARGER_OBJECT_H
#define ATG_ENGINE_SIM_TURBOCHARGER_OBJECT_H

#include "simulation_object.h"

#include "turbocharger.h"
#include "engine.h"
#include "geometry_generator.h"

class TurbochargerObject : public SimulationObject {
    public:
        TurbochargerObject();
        virtual ~TurbochargerObject();

        virtual void generateGeometry();
        virtual void render(const ViewParameters *view);
        virtual void process(float dt);
        virtual void destroy();

        Turbocharger *m_turbocharger;
        Engine *m_engine;
        int m_index;

    protected:
        // Supercharger-specific looks
        void generateRotorBlowerGeometry(int type);
        void generateCentrifugalGeometry();

        // --- Exhaust visuals (turbochargers only) --------------------------
        // World placement of the turbo graphic; also used by the exhaust
        // pipe and stack so they follow position_x / position_y.
        void getTurboPlacement(float *centerX, float *centerY, float *radius) const;

        // Procedural exhaust pipes from the engine's cylinder heads to the
        // turbine housing (volute with an inlet where the pipes connect),
        // the stack going up from the turbo, and the small crackle flames
        // at the top of the stack.
        void generateExhaustGeometry();
        void generateTurbineHousingGeometry();
        void generateFlameGeometry();
        void updateFlameState();

        GeometryGenerator::GeometryIndices m_housing;
        GeometryGenerator::GeometryIndices m_flange;
        GeometryGenerator::GeometryIndices m_blades;
        GeometryGenerator::GeometryIndices m_hub;
        GeometryGenerator::GeometryIndices m_exhaustPipe;
        GeometryGenerator::GeometryIndices m_stack;
        GeometryGenerator::GeometryIndices m_flameOuter;
        GeometryGenerator::GeometryIndices m_flameInner;

        // Flame animation state
        float m_flameLevel;
        float m_flameTime;
        double m_lastGeometryTime;

        // Top of the exhaust stack (where the flames sit)
        float m_stackTopX;
        float m_stackTopY;
        float m_stackTopWidth;

        // Direction (unit vector, turbo-local) of the turbine inlet and the
        // tilt of the stack mouth, which the crackle flames follow.
        float m_entryDirX;
        float m_entryDirY;
        float m_flameAngle;
};

#endif /* ATG_ENGINE_SIM_TURBOCHARGER_OBJECT_H */
