#ifndef ATG_ENGINE_SIM_AUDIO_PANEL_H
#define ATG_ENGINE_SIM_AUDIO_PANEL_H

#include "ui_element.h"

#include <vector>

// AUDIO screen (m_screen == 6, v1.8.0): the audio mixer page. One row per
// audio trim - volume, convolution (reverb), high-frequency gain,
// low-frequency noise, high-frequency noise and the simulation frequency -
// plus the read-only leveler meter. Each adjustable row has a [-] box, a
// bar and a [+] box: click [-] / [+] to step (v2.2.0: by 1 %), or click /
// drag the bar to set any value. Replaces the old [Z]/[X]/[C]/[V]/[B]/[N] +
// wheel hotkeys. Click outside the rows (or [Tab]) to go back to the dash.
//
// v2.2.0: SETTINGS mode (opened from the main menu): the same mixer rows
// plus a FULLSCREEN toggle; clicking outside the rows (or BACK) returns to
// the main menu.
class AudioPanel : public UiElement {
    public:
        AudioPanel();
        virtual ~AudioPanel();

        virtual void initialize(EngineSimApplication *app) override;
        virtual void update(float dt) override;
        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;
        virtual void onMouseDown(const Point &mouseLocal) override;
        virtual void onDrag(const Point &p0, const Point &mouse0, const Point &mouse) override;
        virtual void onMouseUp(const Point &mouseLocal) override;

        void setActive(bool active);

        // v2.2.0: main-menu SETTINGS mode (mixer rows + FULLSCREEN toggle).
        void setSettingsMode(bool settings) {
            m_settingsMode = settings;
            m_dragRow = -1;
            m_geometryValid = false;
        }
        bool isSettingsMode() const { return m_settingsMode; }

    protected:
        struct RowGeometry {
            Bounds row;
            Bounds minus;
            Bounds bar;
            Bounds plus;
        };

        void layoutGeometry();
        void setRowFromBar(int row, float x);

        std::vector<RowGeometry> m_rows;
        bool m_geometryValid;
        bool m_settingsMode = false;
        int m_dragRow = -1;
        Bounds m_fullscreenButton;
};

#endif /* ATG_ENGINE_SIM_AUDIO_PANEL_H */