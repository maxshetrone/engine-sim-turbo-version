#ifndef ATG_ENGINE_SIM_IMPORT_THEME_BUTTON_H
#define ATG_ENGINE_SIM_IMPORT_THEME_BUTTON_H

#include "ui_button.h"

// The IMPORT THEME button in the info panel: picks a theme .mr file from
// anywhere, copies it into assets/themes and selects it right away (the same
// thing [F4] does, with the newly imported theme active).
class ImportThemeButton : public UiButton {
    public:
        ImportThemeButton();
        virtual ~ImportThemeButton();

        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);
};

#endif /* ATG_ENGINE_SIM_IMPORT_THEME_BUTTON_H */
