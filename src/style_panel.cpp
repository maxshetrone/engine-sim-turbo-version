#include "../include/style_panel.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

#include <cmath>
#include <cstdio>

StylePanel::StylePanel() {
    m_layoutThemeCount = -1;
    m_layoutLayoutCount = -1;
    m_geometryValid = false;
}

StylePanel::~StylePanel() {
    /* void */
}

void StylePanel::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);
}

void StylePanel::update(float dt) {
    // The hover hit-test (UiElement::mouseOver) uses m_mouseBounds: the
    // bounds must be mirrored there every frame, like UiButton does, or
    // clicks never reach the panel (v1.7.1 fix).
    m_mouseBounds = m_bounds;
    UiElement::update(dt);
}

void StylePanel::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
    m_geometryValid = false;
}

void StylePanel::drawImage(ysTexture *texture, const Bounds &bounds, float alpha) {
    if (texture == nullptr) return;

    const float h = (float)m_app->getScreenHeight();
    m_app->drawUiImage(texture,
        bounds.left(), h - bounds.top(),
        bounds.right(), h - bounds.bottom(), alpha);
}

void StylePanel::layoutGeometry() {
    const int themeCount = m_app->getThemeCount();
    const int layoutCount = m_app->getLayoutCount();

    if (m_geometryValid
        && themeCount == m_layoutThemeCount
        && layoutCount == m_layoutLayoutCount)
    {
        return;
    }

    m_geometryValid = true;
    m_layoutThemeCount = themeCount;
    m_layoutLayoutCount = layoutCount;
    m_themeCards.clear();
    m_layoutCards.clear();

    const Bounds inner = m_bounds.inset(18.0f);
    const Bounds body = inner.verticalSplit(0.055f, 0.915f);
    const Bounds themesArea = body.horizontalSplit(0.0f, 0.355f).inset(4.0f);
    const Bounds layoutsArea = body.horizontalSplit(0.375f, 1.0f).inset(4.0f);

    // Themes: 2 columns of swatch cards, below the section header.
    {
        const float header = 30.0f;
        const int cols = 2;
        const int rows = (themeCount + cols - 1) / cols;
        const Bounds grid(themesArea.left(), themesArea.right(),
            themesArea.bottom(), themesArea.top() - header);

        for (int i = 0; i < themeCount; ++i) {
            const int col = i % cols;
            const int row = i / cols;
            Card c;
            c.index = i;
            c.bounds = grid
                .horizontalSplit(col / (float)cols, (col + 1) / (float)cols)
                .verticalSplit(1.0f - (row + 1) / (float)rows, 1.0f - row / (float)rows)
                .inset(4.0f);
            m_themeCards.push_back(c);
        }
    }

    // Layouts: 4 columns of thumbnail cards.
    {
        const float header = 30.0f;
        const int cols = 4;
        const int rows = (layoutCount + cols - 1) / cols;
        const Bounds grid(layoutsArea.left(), layoutsArea.right(),
            layoutsArea.bottom(), layoutsArea.top() - header);

        for (int i = 0; i < layoutCount; ++i) {
            const int col = i % cols;
            const int row = i / cols;
            Card c;
            c.index = i;
            c.bounds = grid
                .horizontalSplit(col / (float)cols, (col + 1) / (float)cols)
                .verticalSplit(1.0f - (row + 1) / (float)rows, 1.0f - row / (float)rows)
                .inset(4.0f);
            m_layoutCards.push_back(c);
        }
    }
}

void StylePanel::render() {
    drawFrame(m_bounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    const Bounds inner = m_bounds.inset(18.0f);

    const Bounds titleBounds = inner.verticalSplit(0.92f, 1.0f);
    drawCenteredText("STYLE", titleBounds, titleBounds.height() * 0.60f);

    const Bounds hintBounds = inner.verticalSplit(0.0f, 0.05f);
    drawCenteredText(
        "CLICK A THEME OR LAYOUT TO APPLY   -   CLICK OUTSIDE OR PRESS [TAB] TO GO BACK",
        hintBounds,
        hintBounds.height() * 0.52f);

    const Bounds body = inner.verticalSplit(0.055f, 0.915f);
    const Bounds themesArea = body.horizontalSplit(0.0f, 0.355f).inset(4.0f);
    const Bounds layoutsArea = body.horizontalSplit(0.375f, 1.0f).inset(4.0f);

    layoutGeometry();
    renderThemes(themesArea);
    renderLayouts(layoutsArea);

    UiElement::render();
}

void StylePanel::renderThemes(const Bounds &area) {
    const std::vector<EngineSimApplication::ThemeEntry> &themes = m_app->getThemes();
    const int count = (int)themes.size();

    const Bounds header(area.left(), area.right(), area.top() - 30.0f, area.top());
    drawAlignedText("THEMES (" + std::to_string(count) + ")",
        header, 18.0f, Bounds::lm, Bounds::lm);

    for (const Card &c : m_themeCards) {
        if (c.index < 0 || c.index >= count) continue;
        const ApplicationSettings &s = themes[c.index].settings;

        const ysVector bg = ysColor::srgbiToLinear(s.colorBackground);
        const ysVector fg = ysColor::srgbiToLinear(s.colorForeground);
        const ysVector hl = ysColor::srgbiToLinear(s.colorHighlight1);

        const bool active = (c.index == m_app->getCurrentThemeIndex());

        drawFrame(c.bounds, active ? 2.0f : 1.0f,
            active ? m_app->getHightlight1Color()
                   : mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.35f),
            bg);

        // Colour chips: foreground, highlight, orange, yellow, blue, green.
        const ysVector chips[6] = {
            fg, hl,
            ysColor::srgbiToLinear(s.colorOrange),
            ysColor::srgbiToLinear(s.colorYellow),
            ysColor::srgbiToLinear(s.colorBlue),
            ysColor::srgbiToLinear(s.colorGreen)
        };
        const Bounds chipRow = c.bounds.verticalSplit(0.0f, 0.22f).inset(6.0f);
        for (int k = 0; k < 6; ++k) {
            drawBox(chipRow.horizontalSplit(k / 6.0f, (k + 1) / 6.0f).inset(2.0f), chips[k]);
        }

        // Theme name, drawn in the theme's own foreground colour.
        const Bounds nameBounds = c.bounds.verticalSplit(0.26f, 0.96f).inset(8.0f);
        const std::string &name = themes[c.index].name;
        float fh = nameBounds.height() * 0.62f;
        fh = std::fmin(fh,
            nameBounds.width() / (std::fmax(1.0f, (float)name.size()) * 0.68f));
        fh = std::fmax(8.0f, fh);

        m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(fg));
        drawAlignedText(name, nameBounds, fh, Bounds::lm, Bounds::lm);
        m_app->getTextRenderer()->SetColor(
            ysColor::linearToSrgb(m_app->getForegroundColor()));

        if (active) {
            m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(hl));
            drawAlignedText("ACTIVE", chipRow, chipRow.height() * 0.55f,
                Bounds::rm, Bounds::rm);
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getForegroundColor()));
        }
    }
}

void StylePanel::renderLayouts(const Bounds &area) {
    const int count = m_app->getLayoutCount();

    const Bounds header(area.left(), area.right(), area.top() - 30.0f, area.top());
    drawAlignedText("LAYOUTS (" + std::to_string(count) + ")",
        header, 18.0f, Bounds::lm, Bounds::lm);

    std::vector<EngineSimApplication::PreviewRect> previewRects;

    for (const Card &c : m_layoutCards) {
        if (c.index < 0 || c.index >= count) continue;

        const bool active = (c.index == m_app->getCurrentLayoutIndex());
        const ysVector border = active
            ? m_app->getHightlight1Color()
            : mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.35f);
        const ysVector schematicFill =
            mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.20f);

        drawFrame(c.bounds, active ? 2.0f : 1.0f, border, m_app->getBackgroundColor());

        const Bounds nameBounds = c.bounds.verticalSplit(0.0f, 0.15f);
        const Bounds thumbArea = c.bounds.verticalSplit(0.15f, 1.0f).inset(4.0f);

        // Fit a 16:9 thumbnail into the area.
        float tw = thumbArea.width();
        float th = tw * 9.0f / 16.0f;
        if (th > thumbArea.height()) {
            th = thumbArea.height();
            tw = th * 16.0f / 9.0f;
        }
        const Bounds thumb(tw, th, thumbArea.getPosition(Bounds::center), Bounds::center);

        ysTexture *texture = m_app->getLayoutThumbnail(c.index);
        if (texture != nullptr) {
            // PNG preview (<layout name>.png next to the .layout file).
            drawImage(texture, thumb);
            drawFrame(thumb, 1.0f, border, m_app->getBackgroundColor(), false);
        }
        else {
            // No PNG: draw the cluster schematic.
            drawBox(thumb, mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.05f));

            previewRects.clear();
            m_app->getLayoutPreviewRects(c.index, &previewRects);
            for (const EngineSimApplication::PreviewRect &r : previewRects) {
                const Bounds rb = thumb
                    .horizontalSplit(r.x0, r.x1)
                    .verticalSplit(r.y0, r.y1)
                    .inset(1.5f);
                if (rb.width() > 1.0f && rb.height() > 1.0f) {
                    drawBox(rb, schematicFill);
                }
            }
            drawFrame(thumb, 1.0f, border, m_app->getBackgroundColor(), false);
        }

        const std::string name = m_app->getLayoutName(c.index);
        float fh = nameBounds.height() * 0.72f;
        fh = std::fmin(fh,
            nameBounds.width() / (std::fmax(1.0f, (float)name.size()) * 0.68f));
        fh = std::fmax(7.0f, fh);
        drawCenteredText(name, nameBounds, fh, Bounds::center);

        if (active) {
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getHightlight1Color()));
            drawAlignedText("ACTIVE", nameBounds, fh * 0.8f, Bounds::rm, Bounds::rm);
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getForegroundColor()));
        }
    }
}

void StylePanel::onMouseClick(const Point &mouseLocal) {
    for (const Card &c : m_themeCards) {
        if (c.bounds.overlaps(mouseLocal)) {
            m_app->requestThemeSelect(c.index);
            return;
        }
    }
    for (const Card &c : m_layoutCards) {
        if (c.bounds.overlaps(mouseLocal)) {
            m_app->requestLayoutSelect(c.index);
            return;
        }
    }

    m_app->closeStyleScreen();
}

DemoPanel::DemoPanel() {
    m_layoutCount = -1;
    m_geometryValid = false;
}

DemoPanel::~DemoPanel() {
    /* void */
}

void DemoPanel::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);
}

void DemoPanel::update(float dt) {
    // Mirror the bounds for the hover hit-test (see StylePanel::update).
    m_mouseBounds = m_bounds;
    UiElement::update(dt);
}

void DemoPanel::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
    m_geometryValid = false;
}

void DemoPanel::render() {
    drawFrame(m_bounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    const Bounds inner = m_bounds.inset(18.0f);

    const Bounds titleBounds = inner.verticalSplit(0.92f, 1.0f);
    drawCenteredText("DEMOS", titleBounds, titleBounds.height() * 0.60f);

    const Bounds hintBounds = inner.verticalSplit(0.0f, 0.05f);
    drawCenteredText(
        "CLICK A DEMO ENGINE TO LOAD IT   -   CLICK OUTSIDE OR PRESS [TAB] TO GO BACK",
        hintBounds,
        hintBounds.height() * 0.52f);

    const Bounds body = inner.verticalSplit(0.055f, 0.915f).inset(6.0f);
    const std::vector<EngineSimApplication::DemoEntry> &demos = m_app->getDemos();
    const int count = (int)demos.size();

    if (count == 0) {
        drawCenteredText("NO DEMO ENGINES FOUND", body, 22.0f);
        UiElement::render();
        return;
    }

    if (!m_geometryValid || m_layoutCount != count) {
        m_geometryValid = true;
        m_layoutCount = count;
        m_rows.clear();

        const float step = 1.0f / (float)count;
        for (int i = 0; i < count; ++i) {
            m_rows.push_back(
                body.verticalSplit(1.0f - (i + 1) * step, 1.0f - i * step)
                    .inset(3.0f));
        }
    }

    const std::string &loaded = m_app->getLoadedEngineScript();

    for (int i = 0; i < count && i < (int)m_rows.size(); ++i) {
        const Bounds &row = m_rows[i];
        const bool active = (demos[i].path == loaded);

        drawFrame(row, active ? 2.0f : 1.0f,
            active ? m_app->getHightlight1Color()
                   : mix(m_app->getBackgroundColor(),
                         m_app->getForegroundColor(), 0.25f),
            m_app->getBackgroundColor());

        char number[16];
        snprintf(number, sizeof(number), "%02d", i + 1);

        const Bounds numBounds = row.horizontalSplit(0.0f, 0.05f);
        const Bounds nameBounds = row.horizontalSplit(0.055f, 0.80f);
        const Bounds fileBounds = row.horizontalSplit(0.81f, 1.0f);

        float fh = row.height() * 0.40f;
        fh = std::fmin(fh,
            nameBounds.width()
            / (std::fmax(1.0f, (float)demos[i].name.size()) * 0.68f));
        fh = std::fmax(8.0f, fh);

        drawAlignedText(number, numBounds, fh * 0.9f, Bounds::lm, Bounds::lm);
        drawAlignedText(demos[i].name, nameBounds, fh, Bounds::lm, Bounds::lm);
        drawAlignedText(demos[i].file, fileBounds,
            std::fmax(6.0f, fh * 0.5f), Bounds::rm, Bounds::rm);
    }

    UiElement::render();
}

void DemoPanel::onMouseClick(const Point &mouseLocal) {
    for (int i = 0; i < (int)m_rows.size(); ++i) {
        if (m_rows[i].overlaps(mouseLocal)) {
            m_app->requestDemoLoad(i);
            return;
        }
    }

    m_app->closeDemoScreen();
}

