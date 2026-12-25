#ifndef ATG_ENGINE_SIM_KEYBINDS_PANEL_H
#define ATG_ENGINE_SIM_KEYBINDS_PANEL_H

#include "ui_element.h"

#include <string>
#include <utility>
#include <vector>

// Full-screen page listing every key binding and what it does. Opened with
// the KEYBINDS button (or [Tab] cycling through the screens).
class KeybindsPanel : public UiElement {
    public:
        typedef std::pair<std::string, std::string> Row;

    public:
        KeybindsPanel();
        virtual ~KeybindsPanel();

        virtual void initialize(EngineSimApplication *app) override;
        virtual void update(float dt) override;
        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        // Visible + clickable (clicking anywhere on the page goes back).
        void setActive(bool active);

    protected:
        void renderColumn(const std::vector<Row> &rows, const Bounds &bounds);

        std::vector<Row> m_drivingKeys;
        std::vector<Row> m_systemKeys;
};

#endif /* ATG_ENGINE_SIM_KEYBINDS_PANEL_H */
