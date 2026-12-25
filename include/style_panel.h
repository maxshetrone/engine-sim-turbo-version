#ifndef ATG_ENGINE_SIM_STYLE_PANEL_H
#define ATG_ENGINE_SIM_STYLE_PANEL_H

#include "ui_element.h"

#include <vector>

// STYLE screen (m_screen == 4): every theme as a colour-swatch card and
// every layout as a thumbnail card (a PNG with the same name as the
// .layout when present, otherwise a cluster schematic). Click a card to
// apply it (it returns to the dash); click anywhere else (or [Tab]) to go
// back. Replaces the old [F4] / [F5] cycling.
class StylePanel : public UiElement {
    public:
        StylePanel();
        virtual ~StylePanel();

        virtual void initialize(EngineSimApplication *app) override;
        virtual void update(float dt) override;
        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);

    protected:
        struct Card {
            int index;
            Bounds bounds;
        };

        void layoutGeometry();
        void renderThemes(const Bounds &area);
        void renderLayouts(const Bounds &area);

        // Draws a texture on a (bottom-left) bounds, converting to the
        // top-left pixel coordinates the image renderer expects.
        void drawImage(ysTexture *texture, const Bounds &bounds, float alpha = 1.0f);

        std::vector<Card> m_themeCards;
        std::vector<Card> m_layoutCards;
        int m_layoutThemeCount;
        int m_layoutLayoutCount;
        bool m_geometryValid;
};

// DEMOS screen (m_screen == 5): the demo engine browser. Every engine in
// assets/engines/turbo-mod-demos/ is listed with its script name; click a
// row to load it and return to the dash.
class DemoPanel : public UiElement {
    public:
        DemoPanel();
        virtual ~DemoPanel();

        virtual void initialize(EngineSimApplication *app) override;
        virtual void update(float dt) override;
        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);

    protected:
        std::vector<Bounds> m_rows;
        int m_layoutCount;
        bool m_geometryValid;
};

#endif /* ATG_ENGINE_SIM_STYLE_PANEL_H */
