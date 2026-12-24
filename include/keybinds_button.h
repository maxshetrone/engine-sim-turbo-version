#ifndef ATG_ENGINE_SIM_KEYBINDS_BUTTON_H
#define ATG_ENGINE_SIM_KEYBINDS_BUTTON_H

#include "ui_button.h"

// The KEYBINDS button next to LOAD ENGINE: switches the app to the keybinds
// screen (all key bindings listed on one page).
class KeybindsButton : public UiButton {
    public:
        KeybindsButton();
        virtual ~KeybindsButton();

        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);
};

#endif /* ATG_ENGINE_SIM_KEYBINDS_BUTTON_H */
