#include "../include/audio_panel.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

#include <cmath>
#include <cstdio>

namespace {

const char *kRowLabels[] = {
    "VOLUME",
    "CONVOLUTION",
    "HIGH-FREQ. GAIN",
    "LOW-FREQ. NOISE",
    "HIGH-FREQ. NOISE",
    "SIM. FREQUENCY",
    "LEVELER (AUTO)"
};

const int kRowCount = 7;

} // anonymous namespace

AudioPanel::AudioPanel() {
    m_geometryValid = false;
}

AudioPanel::~AudioPanel() {
    /* void */
}

void AudioPanel::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);
}

void AudioPanel::update(float dt) {
    // Mirror the bounds for the hover hit-test (see StylePanel::update).
    m_mouseBounds = m_bounds;
    UiElement::update(dt);
}

void AudioPanel::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
    m_geometryValid = false;
}

void AudioPanel::layoutGeometry() {
    if (m_geometryValid) return;

    m_geometryValid = true;
    m_rows.clear();

    const Bounds inner = m_bounds.inset(18.0f);
    // v2.2.0: in SETTINGS mode the bottom band holds the FULLSCREEN toggle.
    const Bounds body = inner.verticalSplit(m_settingsMode ? 0.16f : 0.06f, 0.92f).inset(6.0f);
    const float step = 1.0f / (float)kRowCount;

    for (int i = 0; i < kRowCount; ++i) {
        RowGeometry g;
        g.row = body.verticalSplit(1.0f - (i + 1) * step, 1.0f - i * step).inset(4.0f);
        g.minus = g.row.horizontalSplit(0.0f, 0.045f).inset(4.0f);
        g.bar = g.row.horizontalSplit(0.33f, 0.72f);
        g.plus = g.row.horizontalSplit(0.955f, 1.0f).inset(4.0f);
        m_rows.push_back(g);
    }
}

// v2.2.0: a bar is a slider - the x position inside the bar is the value
// (0 = left end, 1 = right end).
void AudioPanel::setRowFromBar(int row, float x) {
    if (row < 0 || row >= (int)m_rows.size()) return;

    const Bounds bar = m_rows[row].bar.inset(4.0f);
    if (bar.width() <= 0.0f) return;

    double f = (double)((x - bar.left()) / bar.width());
    if (f < 0.0) f = 0.0;
    if (f > 1.0) f = 1.0;
    m_app->setAudioTrimNormalized(row, f);
}

void AudioPanel::onMouseDown(const Point &mouseLocal) {
    layoutGeometry();

    for (int i = 0; i < (int)m_rows.size()
        && i < EngineSimApplication::AudioTrimRowCount; ++i)
    {
        const RowGeometry &g = m_rows[i];
        if (g.minus.overlaps(mouseLocal) || g.plus.overlaps(mouseLocal)) continue;
        if (g.bar.overlaps(mouseLocal)) {
            m_dragRow = i;
            setRowFromBar(i, mouseLocal.x);
            return;
        }
    }
}

void AudioPanel::onDrag(const Point &p0, const Point &mouse0, const Point &mouse) {
    if (m_dragRow < 0) return;
    setRowFromBar(m_dragRow, mouse.x);
}

void AudioPanel::onMouseUp(const Point &mouseLocal) {
    m_dragRow = -1;
}

void AudioPanel::render() {
    drawFrame(m_bounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    const Bounds inner = m_bounds.inset(18.0f);

    const Bounds titleBounds = inner.verticalSplit(0.92f, 1.0f);
    drawCenteredText(m_settingsMode ? "SETTINGS" : "AUDIO", titleBounds,
        titleBounds.height() * 0.60f);

    const Bounds hintBounds = inner.verticalSplit(0.0f, 0.055f);
    drawCenteredText(
        m_settingsMode
            ? "DRAG THE BARS OR CLICK [-] / [+] TO ADJUST   -   CLICK OUTSIDE TO GO BACK"
            : "DRAG THE BARS OR CLICK [-] / [+] TO ADJUST   -   CLICK OUTSIDE OR PRESS [TAB] TO GO BACK",
        hintBounds,
        hintBounds.height() * 0.52f);

    layoutGeometry();

    for (int i = 0; i < (int)m_rows.size() && i < kRowCount; ++i) {
        const RowGeometry &g = m_rows[i];
        const bool adjustable = (i < EngineSimApplication::AudioTrimRowCount);

        drawFrame(g.row, 1.0f,
            mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.25f),
            m_app->getBackgroundColor());

        const float fh = std::fmin(g.row.height() * 0.42f, 26.0f);

        if (adjustable) {
            drawFrame(g.minus, 1.0f,
                m_app->getForegroundColor(), m_app->getBackgroundColor());
            drawCenteredText("-", g.minus, fh, Bounds::center);
            drawFrame(g.plus, 1.0f,
                m_app->getForegroundColor(), m_app->getBackgroundColor());
            drawCenteredText("+", g.plus, fh, Bounds::center);
        }

        const Bounds labelBounds = g.row.horizontalSplit(0.05f, 0.32f);
        drawAlignedText(kRowLabels[i], labelBounds.inset(4.0f), fh, Bounds::lm, Bounds::lm);

        // The bar: an outline with a fill up to the value.
        const Bounds bar = g.bar.inset(4.0f);
        drawFrame(bar, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor(), false);

        const double normalized = adjustable
            ? m_app->getAudioTrimNormalized(i)
            : m_app->getAudioLevelerNormalized();
        const float f = (float)std::fmin(1.0, std::fmax(0.0, normalized));
        if (f > 0.001f) {
            const Bounds fill = bar.inset(3.0f).horizontalSplit(0.0f, f);
            if (fill.width() > 1.0f) {
                drawBox(fill, mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.6f));
            }
        }

        std::string text;
        if (adjustable) {
            text = m_app->getAudioTrimText(i);
        }
        else {
            char buffer[32];
            snprintf(buffer, sizeof(buffer), "%.0f %%", normalized * 100.0);
            text = buffer;
        }

        const Bounds valueBounds = g.row.horizontalSplit(0.73f, 0.95f);
        drawAlignedText(text, valueBounds.inset(4.0f), fh, Bounds::rm, Bounds::rm);
    }

    // v2.2.0: SETTINGS mode extras - the FULLSCREEN toggle.
    if (m_settingsMode) {
        const Bounds footer = inner.verticalSplit(0.06f, 0.155f).inset(6.0f);
        m_fullscreenButton = footer.horizontalSplit(0.28f, 0.72f).inset(4.0f);

        const bool fullscreen = m_app->getEngine()->GetGameWindow()->GetWindowStyle()
            == ysWindow::WindowStyle::Fullscreen;
        drawFrame(m_fullscreenButton, 1.0f,
            m_app->getForegroundColor(), m_app->getBackgroundColor());
        drawCenteredText(fullscreen ? "FULLSCREEN: ON" : "FULLSCREEN: OFF",
            m_fullscreenButton, m_fullscreenButton.height() * 0.52f, Bounds::center);

        const Bounds backHint = inner.verticalSplit(0.155f, 0.20f);
        drawCenteredText("CLICK OUTSIDE THE ROWS TO GO BACK TO THE MAIN MENU",
            backHint, backHint.height() * 0.52f);
    }

    UiElement::render();
}

void AudioPanel::onMouseClick(const Point &mouseLocal) {
    layoutGeometry();

    // v2.2.0: SETTINGS mode - the FULLSCREEN toggle.
    if (m_settingsMode && m_fullscreenButton.overlaps(mouseLocal)) {
        ysWindow *window = m_app->getEngine()->GetGameWindow();
        if (window->GetWindowStyle() != ysWindow::WindowStyle::Fullscreen) {
            window->SetWindowStyle(ysWindow::WindowStyle::Fullscreen);
            m_app->getInfoCluster()->setLogMessage("Entered fullscreen mode");
        }
        else {
            window->SetWindowStyle(ysWindow::WindowStyle::Windowed);
            m_app->getInfoCluster()->setLogMessage("Exited fullscreen mode");
        }
        return;
    }

    for (int i = 0; i < (int)m_rows.size()
        && i < EngineSimApplication::AudioTrimRowCount; ++i)
    {
        const RowGeometry &g = m_rows[i];
        if (g.minus.overlaps(mouseLocal)) {
            m_app->adjustAudioTrim(i, -1);
            return;
        }
        if (g.plus.overlaps(mouseLocal)) {
            m_app->adjustAudioTrim(i, +1);
            return;
        }
        if (g.bar.overlaps(mouseLocal)) {
            // v2.2.0: the bar is a slider - the value was already set by
            // onMouseDown / onDrag, only swallow the click here.
            return;
        }
    }

    // Clicked outside the rows: back to the dash (or the main menu in
    // SETTINGS mode).
    if (m_settingsMode) m_app->closeSettingsScreen();
    else m_app->closeAudioScreen();
}