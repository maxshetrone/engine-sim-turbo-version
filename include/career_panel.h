#ifndef ATG_ENGINE_SIM_CAREER_PANEL_H
#define ATG_ENGINE_SIM_CAREER_PANEL_H

#include "ui_element.h"

#include <string>
#include <vector>

// CAREER hub (m_screen == 9, v2.0.0): credits, the upgrade shop (click a row
// to buy - upgrades unlock parts for the in-game script editor), the event
// list (completed automatically from dyno pulls and drag strip results) and
// the buttons: DRIVE (dash) / EDIT SCRIPT (editor) / RESET SCRIPT / MAIN MENU.
class CareerPanel : public UiElement {
    public:
        CareerPanel();
        virtual ~CareerPanel();

        virtual void initialize(EngineSimApplication *app) override;
        virtual void update(float dt) override;
        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;

        void setActive(bool active);

    protected:
        void layout();
        void setMessage(const std::string &message, bool error);

        std::vector<Bounds> m_upgradeRows;
        std::vector<Bounds> m_eventRows;
        std::vector<Bounds> m_runButtons;   // v2.2.0: [RUN] per event (test driver)
        std::vector<Bounds> m_carRows;      // v2.2.0: the garage cars
        Bounds m_driveButton;
        Bounds m_editButton;
        Bounds m_resetButton;
        Bounds m_menuButton;
        std::string m_message;
        bool m_messageError;
        bool m_geometryValid;
};

#endif /* ATG_ENGINE_SIM_CAREER_PANEL_H */