#ifndef ATG_ENGINE_SIM_LOAD_ENGINE_BUTTON_H
#define ATG_ENGINE_SIM_LOAD_ENGINE_BUTTON_H

#include "ui_button.h"

class LoadEngineButton : public UiButton {
    public:
        LoadEngineButton();
        virtual ~LoadEngineButton();

        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);
};

#endif /* ATG_ENGINE_SIM_LOAD_ENGINE_BUTTON_H */
