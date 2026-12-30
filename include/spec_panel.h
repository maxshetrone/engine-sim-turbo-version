#ifndef ATG_ENGINE_SIM_SPEC_PANEL_H
#define ATG_ENGINE_SIM_SPEC_PANEL_H

#include "ui_element.h"

// ENGINE SPEC screen (m_screen == 7, v1.8.0): a read-only card of the loaded
// engine - displacement, bore x stroke, redline, forced induction, nitrous,
// gearbox, vehicle and the current live-tuning values. Click anywhere (or
// [Tab]) to go back to the dash.
class SpecPanel : public UiElement {
    public:
        SpecPanel();
        virtual ~SpecPanel();

        virtual void initialize(EngineSimApplication *app) override;
        virtual void update(float dt) override;
        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);
};

#endif /* ATG_ENGINE_SIM_SPEC_PANEL_H */