#include "../include/spec_panel.h"

#include "../include/engine_sim_application.h"

#include <cmath>
#include <vector>

SpecPanel::SpecPanel() {
    /* void */
}

SpecPanel::~SpecPanel() {
    /* void */
}

void SpecPanel::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);
}

void SpecPanel::update(float dt) {
    // Mirror the bounds for the hover hit-test (see StylePanel::update).
    m_mouseBounds = m_bounds;
    UiElement::update(dt);
}

void SpecPanel::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}

void SpecPanel::onMouseClick(const Point &mouseLocal) {
    m_app->closeSpecScreen();
}

void SpecPanel::render() {
    drawFrame(m_bounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    const Bounds inner = m_bounds.inset(18.0f);

    const Bounds titleBounds = inner.verticalSplit(0.92f, 1.0f);
    drawCenteredText("ENGINE SPEC", titleBounds, titleBounds.height() * 0.60f);

    const Bounds hintBounds = inner.verticalSplit(0.0f, 0.055f);
    drawCenteredText(
        "READ-ONLY CARD OF THE LOADED ENGINE   -   CLICK ANYWHERE OR PRESS [TAB] TO GO BACK",
        hintBounds,
        hintBounds.height() * 0.52f);

    const Bounds body = inner.verticalSplit(0.06f, 0.92f).inset(6.0f);

    std::vector<EngineSimApplication::SpecRow> rows;
    m_app->getEngineSpec(&rows);

    if (rows.empty()) {
        drawCenteredText("NO ENGINE LOADED", body, 22.0f);
        UiElement::render();
        return;
    }

    const int count = (int)rows.size();
    const float step = 1.0f / (float)count;

    const float labelWidth = body.width() * 0.40f;
    const float valueWidth = body.width() * 0.56f;
    float fh = body.height() / count * 0.42f;
    for (const EngineSimApplication::SpecRow &row : rows) {
        fh = std::fmin(fh,
            labelWidth / (std::fmax(1.0f, (float)row.label.size()) * 0.68f));
        fh = std::fmin(fh,
            valueWidth / (std::fmax(1.0f, (float)row.value.size()) * 0.68f));
    }
    fh = std::fmax(8.0f, std::fmin(fh, 26.0f));

    for (int i = 0; i < count; ++i) {
        const float top = 1.0f - i * step;
        const float bottom = 1.0f - (i + 1) * step;
        const Bounds row = body.verticalSplit(bottom, top).inset(3.0f);

        const Bounds labelBounds = row.horizontalSplit(0.0f, 0.42f);
        const Bounds valueBounds = row.horizontalSplit(0.42f, 1.0f);

        drawAlignedText(rows[i].label, labelBounds.inset(4.0f), fh, Bounds::lm, Bounds::lm);
        drawAlignedText(rows[i].value, valueBounds.inset(4.0f), fh, Bounds::rm, Bounds::rm);
    }

    UiElement::render();
}