#ifndef ATG_ENGINE_SIM_SCREEN_BUTTON_H
#define ATG_ENGINE_SIM_SCREEN_BUTTON_H

#include "ui_button.h"

// v2.2.0: quick-jump buttons in the dash info panel. [Tab] now only toggles
// between the dash and the engine view, so the AUDIO and ENGINE SPEC pages
// and the career hub are opened from these buttons instead.
class ScreenButton : public UiButton {
    public:
        enum Target { Audio = 0, Spec, CareerHub };

        ScreenButton();
        virtual ~ScreenButton();

        // addElement<> default-constructs, so the target is set afterwards.
        void setTarget(Target target);

        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);

    protected:
        Target m_target;
};

#endif /* ATG_ENGINE_SIM_SCREEN_BUTTON_H */
