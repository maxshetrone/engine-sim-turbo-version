#include "../include/load_engine_button.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

LoadEngineButton::LoadEngineButton() {
    m_text = "LOAD ENGINE";
    m_fontSize = 20.0f;
}

LoadEngineButton::~LoadEngineButton() {
    /* void */
}

void LoadEngineButton::render() {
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

void LoadEngineButton::onMouseClick(const Point &mouseLocal) {
    m_app->requestEngineLoadDialog();
}

void LoadEngineButton::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}
