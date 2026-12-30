#ifndef ATG_ENGINE_SIM_BUILDER_PANEL_H
#define ATG_ENGINE_SIM_BUILDER_PANEL_H

#include "ui_element.h"

#include <string>
#include <vector>

// ENGINE BUILDER (m_screen == 11, career mode since v2.1.0): tune the engine
// with values instead of code - bore, stroke, redline, boost... Each row
// shows the value with [-] / [+] buttons; the right panel explains what the
// value is and what higher / lower values do. Boost parts stay locked until
// the matching upgrade is bought in the garage.
class BuilderPanel : public UiElement {
    public:
        BuilderPanel();
        virtual ~BuilderPanel();

        virtual void initialize(EngineSimApplication *app) override;
        virtual void update(float dt) override;
        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;
        virtual void onMouseScroll(int mouseScroll) override;

        void setActive(bool active);
        void open();                                       // (re)load the values
        void setResult(const std::string &message, bool error);

    protected:
        void layout();
        void adjust(int index, float direction);
        void buildScript();
        std::string formatValue(int index) const;
        int visibleRows() const;
        float drawWrapped(const std::string &text, Bounds bounds, float fontHeight,
            float lineHeight, const ysVector &color);
        void setStatus(const std::string &message, bool error);

        std::string m_stockText;
        std::string m_scriptText;
        std::vector<float> m_values;

        int m_selected;
        int m_scrollRow;
        int m_selectedVisible;

        std::string m_status;
        bool m_statusError;

        Bounds m_listBounds;
        Bounds m_detailBounds;
        Bounds m_applyButton;
        Bounds m_resetButton;
        Bounds m_backButton;
        float m_rowHeight;
};

#endif /* ATG_ENGINE_SIM_BUILDER_PANEL_H */