#include "../include/main_menu_panel.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

MainMenuPanel::MainMenuPanel() {
    /* void */
}

MainMenuPanel::~MainMenuPanel() {
    /* void */
}

void MainMenuPanel::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);
}

void MainMenuPanel::update(float dt) {
    // Mirror the bounds for the hover hit-test (see StylePanel::update).
    m_mouseBounds = m_bounds;
    UiElement::update(dt);
}

void MainMenuPanel::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}

void MainMenuPanel::layout() {
    const Bounds inner = m_bounds.inset(60.0f);
    const Bounds buttonRow = inner.verticalSplit(0.33f, 0.68f);
    m_creativeButton = buttonRow.horizontalSplit(0.08f, 0.47f).inset(10.0f);
    m_careerButton = buttonRow.horizontalSplit(0.53f, 0.92f).inset(10.0f);
    // v2.1.0: the free SCRIPT EDITOR sandbox lives on its own main menu button.
    m_editorButton = inner.verticalSplit(0.14f, 0.27f).horizontalSplit(0.25f, 0.75f).inset(10.0f);
    // v2.2.0: SETTINGS (audio mixer + fullscreen toggle).
    m_settingsButton = inner.verticalSplit(0.015f, 0.105f).horizontalSplit(0.33f, 0.67f).inset(10.0f);
}

void MainMenuPanel::render() {
    drawFrame(m_bounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    const Bounds inner = m_bounds.inset(60.0f);

    const Bounds titleBounds = inner.verticalSplit(0.80f, 0.94f);
    drawCenteredText("ENGINE SIMULATOR", titleBounds, titleBounds.height() * 0.62f);

    const Bounds versionBounds = inner.verticalSplit(0.72f, 0.80f);
    drawCenteredText(
        "ES2D TURBO VERSION  v" + EngineSimApplication::getBuildVersion(),
        versionBounds, versionBounds.height() * 0.42f);

    layout();

    // CREATIVE MODE card
    drawFrame(m_creativeButton, 2.0f,
        m_app->getHightlight1Color(), m_app->getBackgroundColor());
    {
        const Bounds t = m_creativeButton.verticalSplit(0.62f, 0.92f);
        drawCenteredText("CREATIVE MODE", t, t.height() * 0.55f);
        const Bounds d = m_creativeButton.verticalSplit(0.16f, 0.58f).inset(14.0f);
        drawCenteredText("FREE BUILD", d.verticalSplit(0.45f, 1.0f), d.height() * 0.30f);
        drawCenteredText("EVERY ENGINE, EVERY PART, NO LIMITS", d.verticalSplit(0.0f, 0.45f), d.height() * 0.26f);
    }

    // CAREER MODE card
    drawFrame(m_careerButton, 2.0f,
        m_app->getHightlight1Color(), m_app->getBackgroundColor());
    {
        const Bounds t = m_careerButton.verticalSplit(0.62f, 0.92f);
        drawCenteredText("CAREER MODE", t, t.height() * 0.55f);
        const Bounds d = m_careerButton.verticalSplit(0.16f, 0.58f).inset(14.0f);
        drawCenteredText("START STOCK, EARN CREDITS, UNLOCK PARTS", d.verticalSplit(0.45f, 1.0f), d.height() * 0.30f);
        drawCenteredText("AND CODE YOUR ENGINE IN THE IN-GAME EDITOR", d.verticalSplit(0.0f, 0.45f), d.height() * 0.26f);
    }

    // SCRIPT EDITOR button (v2.1.0)
    drawFrame(m_editorButton, 2.0f,
        m_app->getHightlight1Color(), m_app->getBackgroundColor());
    {
        const Bounds t = m_editorButton.verticalSplit(0.56f, 0.97f);
        drawCenteredText("SCRIPT EDITOR", t, t.height() * 0.60f);
        const Bounds d = m_editorButton.verticalSplit(0.04f, 0.54f);
        drawCenteredText("FREE SANDBOX - CODE THE ENGINE IN-GAME + IN-DEPTH GUIDE",
            d, d.height() * 0.48f, Bounds::center);
    }

    // SETTINGS button (v2.2.0)
    drawFrame(m_settingsButton, 2.0f,
        m_app->getHightlight1Color(), m_app->getBackgroundColor());
    {
        const Bounds t = m_settingsButton.verticalSplit(0.42f, 0.95f);
        drawCenteredText("SETTINGS", t, t.height() * 0.58f);
        const Bounds d = m_settingsButton.verticalSplit(0.04f, 0.42f);
        drawCenteredText("AUDIO MIXER + FULLSCREEN", d, d.height() * 0.55f, Bounds::center);
    }

    const Bounds hintBounds = inner.verticalSplit(0.0f, 0.10f);
    drawCenteredText("CLICK A MODE TO START   -   [ESC] QUIT",
        hintBounds, hintBounds.height() * 0.40f);

    UiElement::render();
}

void MainMenuPanel::onMouseClick(const Point &mouseLocal) {
    layout();
    // Deferred (the mode switch loads a script, which rebuilds the UI).
    if (m_creativeButton.overlaps(mouseLocal)) {
        m_app->requestMode(0);
    }
    else if (m_careerButton.overlaps(mouseLocal)) {
        m_app->requestMode(1);
    }
    else if (m_editorButton.overlaps(mouseLocal)) {
        m_app->requestMode(2);
    }
    else if (m_settingsButton.overlaps(mouseLocal)) {
        m_app->openSettingsScreen();
    }
}