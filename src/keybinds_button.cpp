#include "../include/keybinds_button.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

KeybindsButton::KeybindsButton() {
    m_text = "KEYBINDS";
    // Shares the info panel button area with the other three buttons.
    m_fontSize = 12.0f;
}

KeybindsButton::~KeybindsButton() {
    /* void */
}

void KeybindsButton::render() {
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

void KeybindsButton::onMouseClick(const Point &mouseLocal) {
    m_app->openKeybindsScreen();
}

void KeybindsButton::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}
