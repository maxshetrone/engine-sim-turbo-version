#ifndef ATG_ENGINE_SIM_MAIN_MENU_PANEL_H
#define ATG_ENGINE_SIM_MAIN_MENU_PANEL_H

#include "ui_element.h"

// MAIN MENU (m_screen == 8, v2.0.0): shown at startup. CREATIVE MODE is the
// free sandbox (everything unlocked); CAREER MODE starts with a stock car,
// credits, upgrades, events and the in-game script editor.
class MainMenuPanel : public UiElement {
    public:
        MainMenuPanel();
        virtual ~MainMenuPanel();

        virtual void initialize(EngineSimApplication *app) override;
        virtual void update(float dt) override;
        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);

    protected:
        void layout();

        Bounds m_creativeButton;
        Bounds m_careerButton;
        Bounds m_editorButton;
        Bounds m_settingsButton;   // v2.2.0: audio mixer + fullscreen
};

#endif /* ATG_ENGINE_SIM_MAIN_MENU_PANEL_H */