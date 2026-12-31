#include "../include/screen_button.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

ScreenButton::ScreenButton() : m_target(Audio) {
    m_fontSize = 12.0f;
    setTarget(Audio);
}

ScreenButton::~ScreenButton() {
    /* void */
}

void ScreenButton::setTarget(Target target) {
    m_target = target;
    switch (target) {
        case Audio: m_text = "AUDIO"; break;
        case Spec: m_text = "ENGINE SPEC"; break;
        default: m_text = "CAREER HUB"; break;
    }
}

void ScreenButton::render() {
    ysVector color = m_app->getBackgroundColor();
    if (isMouseHeld()) {
        color = mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.02f);
    }
    else if (isMouseOver()) {
        color = mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.01f);
    }

    drawFrame(m_bounds, 1.0, m_app->getForegroundColor(), color);
    drawCenteredText(m_text, m_bounds, m_fontSize, Bounds::center);
}

void ScreenButton::onMouseClick(const Point &mouseLocal) {
    switch (m_target) {
        case Audio: m_app->openAudioScreen(); break;
        case Spec: m_app->openSpecScreen(); break;
        default: m_app->openCareerHub(); break;
    }
}

void ScreenButton::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}
