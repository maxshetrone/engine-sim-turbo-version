#include "../include/career_panel.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

#include <cmath>
#include <cstdio>

CareerPanel::CareerPanel() {
    m_messageError = false;
    m_geometryValid = false;
}

CareerPanel::~CareerPanel() {
    /* void */
}

void CareerPanel::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);
}

void CareerPanel::update(float dt) {
    // Mirror the bounds for the hover hit-test (see StylePanel::update).
    m_mouseBounds = m_bounds;
    UiElement::update(dt);
}

void CareerPanel::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
    m_geometryValid = false;
}

void CareerPanel::setMessage(const std::string &message, bool error) {
    m_message = message;
    m_messageError = error;
}

void CareerPanel::layout() {
    const Bounds inner = m_bounds.inset(18.0f);
    const Bounds body = inner.verticalSplit(0.165f, 0.865f);
    const Bounds left = body.horizontalSplit(0.0f, 0.545f).inset(4.0f);
    const Bounds right = body.horizontalSplit(0.555f, 1.0f).inset(4.0f);

    m_upgradeRows.clear();
    const int upgradeCount = m_app->getUpgradeCount();
    if (upgradeCount > 0) {
        const Bounds list = left.verticalSplit(0.0f, 0.925f);
        const float step = 1.0f / (float)upgradeCount;
        for (int i = 0; i < upgradeCount; ++i) {
            m_upgradeRows.push_back(
                list.verticalSplit(1.0f - (i + 1) * step, 1.0f - i * step).inset(2.0f));
        }
    }

    m_eventRows.clear();
    m_runButtons.clear();
    const int eventCount = m_app->getCareerEventCount();
    if (eventCount > 0) {
        // v2.2.0: the events list shares the right column with the garage.
        const Bounds list = right.verticalSplit(0.0f, 0.725f);
        const float step = 1.0f / (float)eventCount;
        for (int i = 0; i < eventCount; ++i) {
            const Bounds row =
                list.verticalSplit(1.0f - (i + 1) * step, 1.0f - i * step).inset(2.0f);
            m_eventRows.push_back(row);
            m_runButtons.push_back(row.horizontalSplit(0.79f, 1.0f).inset(4.0f));
        }
    }

    m_carRows.clear();
    const int carCount = m_app->getCareerCarCount();
    if (carCount > 0) {
        const Bounds garage = right.verticalSplit(0.735f, 0.925f);
        const Bounds list = garage.verticalSplit(0.0f, 0.78f);
        const float step = 1.0f / (float)carCount;
        for (int i = 0; i < carCount; ++i) {
            m_carRows.push_back(
                list.verticalSplit(1.0f - (i + 1) * step, 1.0f - i * step).inset(2.0f));
        }
    }

    const Bounds buttonBar = inner.verticalSplit(0.07f, 0.145f);
    m_driveButton = buttonBar.horizontalSplit(0.0f, 0.22f).inset(4.0f);
    m_editButton = buttonBar.horizontalSplit(0.23f, 0.47f).inset(4.0f);
    m_resetButton = buttonBar.horizontalSplit(0.48f, 0.72f).inset(4.0f);
    m_menuButton = buttonBar.horizontalSplit(0.73f, 1.0f).inset(4.0f);
}

void CareerPanel::render() {
    drawFrame(m_bounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    const Bounds inner = m_bounds.inset(18.0f);
    layout();

    const Bounds titleBounds = inner.verticalSplit(0.925f, 1.0f);
    {
        const float fh = titleBounds.height() * 0.55f;
        drawAlignedText("CAREER  -  " + m_app->getCareerCarName(),
            titleBounds.horizontalSplit(0.0f, 0.72f).inset(6.0f), fh, Bounds::lm, Bounds::lm);

        char credits[64];
        snprintf(credits, sizeof(credits), "CREDITS: $%d", m_app->getCareerCredits());
        m_app->getTextRenderer()->SetColor(
            ysColor::linearToSrgb(m_app->getHightlight1Color()));
        drawAlignedText(credits, titleBounds.horizontalSplit(0.72f, 1.0f).inset(6.0f),
            fh, Bounds::rm, Bounds::rm);
        m_app->getTextRenderer()->SetColor(
            ysColor::linearToSrgb(m_app->getForegroundColor()));
    }

    // --- Upgrades (left) -----------------------------------------------------
    {
        const Bounds left = inner.verticalSplit(0.165f, 0.865f).horizontalSplit(0.0f, 0.545f).inset(4.0f);
        const Bounds header = left.verticalSplit(0.925f, 1.0f);
        drawAlignedText("UPGRADES  (CLICK TO BUY - UNLOCKS BOOST PARTS FOR THE BUILDER)",
            header.inset(4.0f), header.height() * 0.52f, Bounds::lm, Bounds::lm);

        for (int i = 0; i < (int)m_upgradeRows.size(); ++i) {
            const EngineSimApplication::CareerUpgradeInfo info = m_app->getUpgradeInfo(i);
            const Bounds &row = m_upgradeRows[i];

            ysVector border = mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.25f);
            if (info.owned) border = m_app->getHightlight1Color();
            else if (info.available) border = m_app->getForegroundColor();
            drawFrame(row, info.owned ? 2.0f : 1.0f, border, m_app->getBackgroundColor());

            const float fh = std::fmin(row.height() * 0.30f, 22.0f);
            drawAlignedText(info.name,
                row.horizontalSplit(0.0f, 0.62f).verticalSplit(0.42f, 1.0f).inset(4.0f),
                fh, Bounds::lm, Bounds::lm);
            drawAlignedText(info.desc,
                row.horizontalSplit(0.0f, 0.80f).verticalSplit(0.0f, 0.42f).inset(4.0f),
                std::fmax(8.0f, fh * 0.55f), Bounds::lm, Bounds::lm);

            char cost[64];
            if (info.owned) snprintf(cost, sizeof(cost), "OWNED");
            else snprintf(cost, sizeof(cost), "$%d%s", info.cost, info.available ? "" : " (LOCKED)");
            if (info.owned) {
                m_app->getTextRenderer()->SetColor(
                    ysColor::linearToSrgb(m_app->getHightlight1Color()));
            }
            drawAlignedText(cost, row.horizontalSplit(0.62f, 1.0f).inset(8.0f),
                fh, Bounds::rm, Bounds::rm);
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getForegroundColor()));
        }
    }

    // --- Events (right) ------------------------------------------------------
    {
        const Bounds right = inner.verticalSplit(0.165f, 0.865f).horizontalSplit(0.555f, 1.0f).inset(4.0f);
        const Bounds header = right.verticalSplit(0.925f, 1.0f);
        drawAlignedText("MISSIONS  (CLICK RUN - THE TEST DRIVER RUNS IT)",
            header.inset(4.0f), header.height() * 0.52f, Bounds::lm, Bounds::lm);

        for (int i = 0; i < (int)m_eventRows.size(); ++i) {
            const EngineSimApplication::CareerEventInfo info = m_app->getCareerEventInfo(i);
            const Bounds &row = m_eventRows[i];

            const ysVector border = info.done
                ? m_app->getHightlight1Color()
                : mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.25f);
            drawFrame(row, info.done ? 2.0f : 1.0f, border, m_app->getBackgroundColor());

            const float fh = std::fmin(row.height() * 0.34f, 22.0f);
            drawAlignedText(info.name,
                row.horizontalSplit(0.0f, 0.60f).verticalSplit(0.42f, 1.0f).inset(4.0f),
                fh, Bounds::lm, Bounds::lm);
            drawAlignedText(info.desc,
                row.horizontalSplit(0.0f, 0.80f).verticalSplit(0.0f, 0.42f).inset(4.0f),
                std::fmax(8.0f, fh * 0.60f), Bounds::lm, Bounds::lm);

            char reward[64];
            if (info.done) snprintf(reward, sizeof(reward), "DONE");
            else snprintf(reward, sizeof(reward), "+$%d", info.reward);
            if (info.done) {
                m_app->getTextRenderer()->SetColor(
                    ysColor::linearToSrgb(m_app->getHightlight1Color()));
            }
            drawAlignedText(reward, row.horizontalSplit(0.60f, 0.79f).inset(8.0f),
                fh, Bounds::rm, Bounds::rm);
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getForegroundColor()));

            // v2.2.0: [RUN] - the TEST DRIVER runs this mission for you.
            if (i < (int)m_runButtons.size()) {
                const Bounds &run = m_runButtons[i];
                drawFrame(run, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
                drawCenteredText("RUN", run, std::fmin(run.height() * 0.62f, 18.0f), Bounds::center);
            }
        }
    }

    // --- Garage (v2.2.0: buy / switch cars) ----------------------------------
    {
        const Bounds right = inner.verticalSplit(0.165f, 0.865f).horizontalSplit(0.555f, 1.0f).inset(4.0f);
        const Bounds garage = right.verticalSplit(0.735f, 0.925f);
        const Bounds header = garage.verticalSplit(0.78f, 1.0f);
        drawAlignedText("GARAGE  (CLICK TO BUY / SWITCH CARS)",
            header.inset(4.0f), header.height() * 0.55f, Bounds::lm, Bounds::lm);

        for (int i = 0; i < (int)m_carRows.size(); ++i) {
            const EngineSimApplication::CareerCarInfo info = m_app->getCareerCarInfo(i);
            const Bounds &row = m_carRows[i];

            ysVector border = mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.25f);
            if (info.current) border = m_app->getHightlight1Color();
            else if (info.owned) border = m_app->getForegroundColor();
            drawFrame(row, info.current ? 2.0f : 1.0f, border, m_app->getBackgroundColor());

            const float fh = std::fmin(row.height() * 0.42f, 20.0f);
            drawAlignedText(info.name, row.horizontalSplit(0.0f, 0.62f).inset(6.0f),
                fh, Bounds::lm, Bounds::lm);

            char status[64];
            if (info.current) snprintf(status, sizeof(status), "DRIVING");
            else if (info.owned) snprintf(status, sizeof(status), "OWNED - CLICK TO DRIVE");
            else snprintf(status, sizeof(status), "$%d", info.price);
            if (info.current || info.owned) {
                m_app->getTextRenderer()->SetColor(
                    ysColor::linearToSrgb(m_app->getHightlight1Color()));
            }
            drawAlignedText(status, row.horizontalSplit(0.62f, 1.0f).inset(8.0f),
                fh, Bounds::rm, Bounds::rm);
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getForegroundColor()));
        }
    }

    // --- Buttons -------------------------------------------------------------
    {
        const float fh = m_driveButton.height() * 0.42f;
        auto button = [this, fh](const Bounds &b, const char *label) {
            drawFrame(b, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
            drawCenteredText(label, b, fh, Bounds::center);
        };
        button(m_driveButton, "DRIVE");
        button(m_editButton, "TUNE ENGINE");
        button(m_resetButton, "RESET ENGINE");
        button(m_menuButton, "MAIN MENU");
    }

    // --- Message line --------------------------------------------------------
    {
        const Bounds messageBar = inner.verticalSplit(0.0f, 0.06f);
        if (m_messageError) {
            m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(m_app->getRed()));
        }
        drawCenteredText(
            m_message.empty()
                ? "RUN MISSIONS FOR CREDITS - TUNE IN THE ENGINE BUILDER, BUY UPGRADES AND CARS"
                : m_message,
            messageBar, messageBar.height() * 0.50f, Bounds::center);
        m_app->getTextRenderer()->SetColor(
            ysColor::linearToSrgb(m_app->getForegroundColor()));
    }

    UiElement::render();
}

void CareerPanel::onMouseClick(const Point &mouseLocal) {
    layout();

    for (int i = 0; i < (int)m_upgradeRows.size(); ++i) {
        if (!m_upgradeRows[i].overlaps(mouseLocal)) continue;

        const EngineSimApplication::CareerUpgradeInfo info = m_app->getUpgradeInfo(i);
        if (info.owned) {
            setMessage(info.name + " IS ALREADY OWNED", false);
        }
        else if (!info.available) {
            setMessage(info.name + " NEEDS ANOTHER UPGRADE FIRST", true);
        }
        else if (m_app->getCareerCredits() < info.cost) {
            setMessage("NOT ENOUGH CREDITS FOR " + info.name, true);
        }
        else if (m_app->buyUpgrade(i)) {
            setMessage("BOUGHT: " + info.name + "  (-$" + std::to_string(info.cost) + ")", false);
        }
        return;
    }

    // v2.2.0: [RUN] - the test driver executes the mission.
    for (int i = 0; i < (int)m_runButtons.size(); ++i) {
        if (!m_runButtons[i].overlaps(mouseLocal)) continue;
        m_app->startCareerMission(i);
        return;
    }

    // v2.2.0: garage - buy a car, or switch to an owned one.
    for (int i = 0; i < (int)m_carRows.size(); ++i) {
        if (!m_carRows[i].overlaps(mouseLocal)) continue;

        const EngineSimApplication::CareerCarInfo info = m_app->getCareerCarInfo(i);
        if (info.current) {
            setMessage("YOU ARE DRIVING THE " + info.name, false);
        }
        else if (info.owned) {
            m_app->requestCareerCar(i);
        }
        else if (m_app->getCareerCredits() < info.price) {
            setMessage("NOT ENOUGH CREDITS FOR " + info.name, true);
        }
        else if (m_app->buyCareerCar(i)) {
            setMessage("BOUGHT: " + info.name + "  (-$" + std::to_string(info.price) + ")", false);
            m_app->requestCareerCar(i);
        }
        return;
    }

    if (m_driveButton.overlaps(mouseLocal)) {
        m_app->closeCareerHub();
        return;
    }
    if (m_editButton.overlaps(mouseLocal)) {
        // v2.1.0: career tuning is the value-based ENGINE BUILDER.
        m_app->openBuilder();
        return;
    }
    if (m_resetButton.overlaps(mouseLocal)) {
        // Deferred: resets the builder values + the car (reopens the builder).
        m_app->requestBuilderReset();
        return;
    }
    if (m_menuButton.overlaps(mouseLocal)) {
        m_app->openMainMenu();
        return;
    }
}
