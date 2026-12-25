#include "../include/style_button.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

StyleButton::StyleButton() {
    m_text = "STYLE";
    // Shares the info panel button area with the other five buttons.
    m_fontSize = 12.0f;
}

StyleButton::~StyleButton() {
    /* void */
}

void StyleButton::render() {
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

void StyleButton::onMouseClick(const Point &mouseLocal) {
    m_app->openStyleScreen();
}

void StyleButton::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}

DemoButton::DemoButton() {
    m_text = "DEMOS";
    m_fontSize = 12.0f;
}

DemoButton::~DemoButton() {
    /* void */
}

void DemoButton::render() {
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

void DemoButton::onMouseClick(const Point &mouseLocal) {
    m_app->openDemoScreen();
}

void DemoButton::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}
