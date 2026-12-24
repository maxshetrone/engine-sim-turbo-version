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

        // World placement of the turbo graphic (follows position_x /
        // position_y / visual_scale).
        void getTurboPlacement(float *centerX, float *centerY, float *radius) const;

        GeometryGenerator::GeometryIndices m_housing;
        GeometryGenerator::GeometryIndices m_blades;
        GeometryGenerator::GeometryIndices m_hub;
};

#endif /* ATG_ENGINE_SIM_TURBOCHARGER_OBJECT_H */
