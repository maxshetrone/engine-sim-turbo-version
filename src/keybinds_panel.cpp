#include "../include/keybinds_panel.h"

#include "../include/engine_sim_application.h"

#include <cmath>

KeybindsPanel::KeybindsPanel() {
    // Driving / engine keys (left column)
    m_drivingKeys = {
        { "Q / W / E / R", "Speed control 1% / 10% / 20% / 100% (WOT)" },
        { "SPACE + WHEEL", "Fine speed control" },
        { "S  (hold)", "Starter" },
        { "A", "Ignition on / off" },
        { "D", "Dyno engage / disengage (saves <engine>_dyno.txt)" },
        { "H", "Dyno hold on / off" },
        { "G + WHEEL", "Dyno hold speed (while hold is on)" },
        { "L", "2-step launch limiter on / off" },
        { "PAGE UP / DOWN", "2-step rpm + / - 100 (Shift: + / - 500)" },
        { "K", "Anti-lag on / off" },
        { "P", "Auto-shift on / off (sequential gearbox mode)" },
        { "O", "Exhaust cutout open / closed" },
        { "I", "Intercooler sprayer on / off" },
        { "J", "Consequences on / off (knock + overboost cut)" },
        { "<- / ->", "Traction control - / + 10%" },
        { "[ / ]", "Previous / next demo engine" },
        { "N6 / N7", "Nitrous: arm / hold to spray" },
        { "N8", "Test driver: auto run (tune with C V B N + wheel)" },
        { "N9", "Dyno ghost: previous pull behind the graph" },
        { "UP / DOWN", "Shift up / down" },
        { "T / U", "Clutch disengage / engage" },
        { "SHIFT  (hold)", "Clutch pressed (hold Y = hold clutch)" },
        { ".  (hold)", "Brakes" },
        { "RETURN", "Reload the engine script" },
    };

    // Audio / view / system keys (right column)
    m_systemKeys = {
        { "TAB", "Switch screen (dash / engine / tach / keybinds / style / demos / audio / spec; career adds hub + editor)" },
        { "EDITOR", "Career script editor: type code, Tab = 4 spaces, Esc = back to hub" },
        { "STYLE / DEMOS", "Dash buttons: pick theme, layout or demo engine" },
        { "AUDIO / SPEC", "[Tab] pages: audio mixer (volume, reverb, noise, sim freq) / engine spec card" },
        { "Z + WHEEL", "Turbo pitch (0.50x - 2.00x)" },
        { "X + WHEEL", "Boost trim (10% - 120% of max boost)" },
        { "C + WHEEL", "Test driver launch rpm" },
        { "V + WHEEL", "Test driver shift rpm" },
        { "B + WHEEL", "Test driver distance: 1/4 mile, 1/2 mile, 1 mile" },
        { "N + WHEEL", "Test driver rolling start: off / 30 / 60 / 90 / 120 km/h" },
        { "M / ,", "Render layer: next / previous" },
        { "1 - 5  (hold)", "Slow motion: 1/10 ... 1/1000 speed" },
        { "F1 / F2", "Rotate engine view (F3 = reset)" },
        { "F", "Fullscreen on / off" },
        { "INSERT", "Start / stop video recording" },
        { "ESC", "Quit (in the script editor: back to the career hub)" },
    };
}

KeybindsPanel::~KeybindsPanel() {
    /* void */
}

void KeybindsPanel::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);
}

void KeybindsPanel::update(float dt) {
    // Mirror the bounds for the hover hit-test (UiElement::mouseOver reads
    // m_mouseBounds) so clicking anywhere on the page goes back.
    m_mouseBounds = m_bounds;
    UiElement::update(dt);
}

void KeybindsPanel::onMouseClick(const Point &mouseLocal) {
    m_app->closeKeybindsScreen();
}

void KeybindsPanel::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}

void KeybindsPanel::render() {
    drawFrame(m_bounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    const Bounds inner = m_bounds.inset(18.0f);

    const Bounds titleBounds = inner.verticalSplit(0.92f, 1.0f);
    drawCenteredText("KEYBINDS", titleBounds, titleBounds.height() * 0.60f);

    const Bounds hintBounds = inner.verticalSplit(0.0f, 0.06f);
    drawCenteredText(
        "CLICK ANYWHERE OR PRESS [TAB] TO GO BACK   -   THE KEYBINDS BUTTON IS ON THE DASH SCREEN",
        hintBounds,
        hintBounds.height() * 0.52f);

    const Bounds body = inner.verticalSplit(0.06f, 0.92f);
    const Bounds left = body.horizontalSplit(0.0f, 0.56f);
    const Bounds right = body.horizontalSplit(0.56f, 1.0f);

    renderColumn(m_drivingKeys, left.inset(6.0f));
    renderColumn(m_systemKeys, right.inset(6.0f));

    UiElement::render();
}

void KeybindsPanel::renderColumn(const std::vector<Row> &rows, const Bounds &bounds) {
    if (rows.empty()) return;

    const int rowCount = (int)rows.size();
    const float step = 1.0f / (float)rowCount;

    const float keyFraction = 0.28f;
    const float descStart = 0.31f;
    const float keyWidth = bounds.width() * (keyFraction - 0.01f);
    const float descWidth = bounds.width() * (1.0f - descStart - 0.01f);

    // Fit the font to both the row height and the longest string of the
    // column (approximate glyph width = 0.68 x height), so nothing runs off
    // the edge on smaller windows.
    const float charAspect = 0.68f;
    float height = bounds.height() / rowCount * 0.42f;
    for (const Row &row : rows) {
        const float keyLength = std::fmax(1.0f, (float)row.first.size());
        const float descLength = std::fmax(1.0f, (float)row.second.size());
        height = std::fmin(height, keyWidth / (keyLength * charAspect));
        height = std::fmin(height, descWidth / (descLength * charAspect));
    }
    height = std::fmax(8.0f, height);

    for (int i = 0; i < rowCount; ++i) {
        const float top = 1.0f - i * step;
        const float bottom = 1.0f - (i + 1) * step;
        const Bounds row = bounds.verticalSplit(bottom, top);

        const Bounds keyBounds = row.horizontalSplit(0.0f, keyFraction);
        const Bounds descBounds = row.horizontalSplit(descStart, 1.0f);

        drawAlignedText(
            rows[i].first, keyBounds.inset(4.0f), height,
            Bounds::rm, Bounds::rm);
        drawAlignedText(
            rows[i].second, descBounds.inset(4.0f), height,
            Bounds::lm, Bounds::lm);
    }
}
