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
        int m_dragRow = -1;
};

#endif /* ATG_ENGINE_SIM_AUDIO_PANEL_H */