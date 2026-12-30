#include "../include/main_menu_button.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

MainMenuButton::MainMenuButton() {
    m_text = "MAIN MENU";
    m_fontSize = 12.0f;
}

MainMenuButton::~MainMenuButton() {
    /* void */
}

void MainMenuButton::render() {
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

void MainMenuButton::onMouseClick(const Point &mouseLocal) {
    m_app->openMainMenu();
}

void MainMenuButton::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}