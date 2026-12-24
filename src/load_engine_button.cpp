#include "../include/load_engine_button.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

LoadEngineButton::LoadEngineButton() {
    m_text = "LOAD ENGINE";
    // The button shares the info panel button area with the KEYBINDS,
    // IMPORT THEME and IMPORT LAYOUT buttons (2x2 grid), so the text has to
    // fit in a quarter of it.
    m_fontSize = 12.0f;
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
