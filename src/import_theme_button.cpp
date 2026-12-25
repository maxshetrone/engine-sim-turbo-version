#include "../include/import_theme_button.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

ImportThemeButton::ImportThemeButton() {
    m_text = "IMPORT THEME";
    // Shares the info panel button area with the other five buttons (3x2
    // grid), so the text has to fit in one cell.
    m_fontSize = 11.0f;
}

ImportThemeButton::~ImportThemeButton() {
    /* void */
}

void ImportThemeButton::render() {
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

void ImportThemeButton::onMouseClick(const Point &mouseLocal) {
    m_app->requestThemeImportDialog();
}

void ImportThemeButton::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}
