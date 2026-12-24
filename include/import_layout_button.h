#ifndef ATG_ENGINE_SIM_IMPORT_LAYOUT_BUTTON_H
#define ATG_ENGINE_SIM_IMPORT_LAYOUT_BUTTON_H

#include "ui_button.h"

// The IMPORT LAYOUT button in the info panel: picks a .layout file from
// anywhere, copies it into assets/layouts and selects it right away (the same
// thing [F5] does, with the newly imported layout active).
class ImportLayoutButton : public UiButton {
    public:
        ImportLayoutButton();
        virtual ~ImportLayoutButton();

        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);
};

#endif /* ATG_ENGINE_SIM_IMPORT_LAYOUT_BUTTON_H */
