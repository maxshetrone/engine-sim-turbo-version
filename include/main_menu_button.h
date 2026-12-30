#ifndef ATG_ENGINE_SIM_MAIN_MENU_BUTTON_H
#define ATG_ENGINE_SIM_MAIN_MENU_BUTTON_H

#include "ui_button.h"

// The MAIN MENU button on the engine-viewer screens (v2.1.0): goes back to
// the main menu (CREATIVE MODE / CAREER MODE / SCRIPT EDITOR).
class MainMenuButton : public UiButton {
    public:
        MainMenuButton();
        virtual ~MainMenuButton();

        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);
};

#endif /* ATG_ENGINE_SIM_MAIN_MENU_BUTTON_H */