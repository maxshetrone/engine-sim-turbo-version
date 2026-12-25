#ifndef ATG_ENGINE_SIM_STYLE_BUTTON_H
#define ATG_ENGINE_SIM_STYLE_BUTTON_H

#include "ui_button.h"

// The STYLE button in the info panel: opens the STYLE screen (all themes and
// layouts as clickable cards). Replaces cycling them with [F4] / [F5].
class StyleButton : public UiButton {
    public:
        StyleButton();
        virtual ~StyleButton();

        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);
};

// The DEMOS button in the info panel: opens the demo engine browser.
class DemoButton : public UiButton {
    public:
        DemoButton();
        virtual ~DemoButton();

        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);
};

#endif /* ATG_ENGINE_SIM_STYLE_BUTTON_H */
