#include "../include/right_gauge_cluster.h"

#include "../include/units.h"
#include "../include/gauge.h"
#include "../include/constants.h"
#include "../include/turbocharger.h"
#include "../include/engine_sim_application.h"

#include <cmath>
#include <sstream>

RightGaugeCluster::RightGaugeCluster() {
    m_engine = nullptr;
    m_simulator = nullptr;

    m_afrCluster = nullptr;
    m_tachometer = nullptr;
    m_speedometer = nullptr;
    m_manifoldVacuumGauge = nullptr;
    m_boostGauge = nullptr;
    m_volumetricEffGauge = nullptr;
    m_intakeCfmGauge = nullptr;
    m_egtGauge = nullptr;
    m_backpressureGauge = nullptr;
    m_nitrousGauge = nullptr;
    m_combusionChamberStatus = nullptr;
    m_throttleDisplay = nullptr;
    m_fuelCluster = nullptr;
    m_isAbsolute = false;
    m_shiftFlash = 0.0;
}

RightGaugeCluster::~RightGaugeCluster() {
    /* void */
}

void RightGaugeCluster::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);

    m_tachometer = addElement<LabeledGauge>();
    m_speedometer = addElement<LabeledGauge>();
    m_manifoldVacuumGauge = addElement<LabeledGauge>();
    m_boostGauge = addElement<LabeledGauge>();
    m_intakeCfmGauge = addElement<LabeledGauge>();
    m_volumetricEffGauge = addElement<LabeledGauge>();
    m_egtGauge = addElement<LabeledGauge>();
    m_backpressureGauge = addElement<LabeledGauge>();
    m_nitrousGauge = addElement<LabeledGauge>();
    m_combusionChamberStatus = addElement<FiringOrderDisplay>();
    m_throttleDisplay = addElement<ThrottleDisplay>();
    m_afrCluster = addElement<AfrCluster>();
    m_fuelCluster = addElement<FuelCluster>();

    m_speedUnits = app->getAppSettings()->speedUnits;
    m_pressureUnits = app->getAppSettings()->pressureUnits;
    m_combusionChamberStatus->m_engine = m_engine;

    constexpr float shortenAngle = (float)units::angle(1.0, units::deg);

    m_tachometer->m_title = "ENGINE SPEED";
    m_tachometer->m_unit = "rpm";
    m_tachometer->m_precision = 0;
    m_tachometer->setLocalPosition({ 0, 0 });
    m_tachometer->m_gauge->m_min = 0;
    m_tachometer->m_gauge->m_max = 7000;
    m_tachometer->m_gauge->m_minorStep = 100;
    m_tachometer->m_gauge->m_majorStep = 1000;
    m_tachometer->m_gauge->m_maxMinorTick = INT_MAX;
    m_tachometer->m_gauge->m_thetaMin = (float)constants::pi * 1.2f;
    m_tachometer->m_gauge->m_thetaMax = -(float)constants::pi * 0.2f;
    m_tachometer->m_gauge->m_needleWidth = 4.0f;
    m_tachometer->m_gauge->m_gamma = 1.0f;
    m_tachometer->m_gauge->m_needleKs = 1000.0f;
    m_tachometer->m_gauge->m_needleKd = 20.0f;
    m_tachometer->m_gauge->setBandCount(3);
    m_tachometer->m_gauge->setBand(
        { m_app->getForegroundColor(), 400, 1000, 3.0f, 6.0f }, 0);
    m_tachometer->m_gauge->setBand(
        { m_app->getOrange(), 5000, 5500, 3.0f, 6.0f, -shortenAngle, shortenAngle }, 1);
    m_tachometer->m_gauge->setBand(
        { m_app->getRed(), 5500, 7000, 3.0f, 6.0f, shortenAngle, -shortenAngle }, 2);

    m_speedometer->m_title = "VEHICLE SPEED";
    m_speedometer->m_unit = "MPH";

    m_speedometer->m_precision = 0;
    m_speedometer->setLocalPosition({ 0, 0 });
    m_speedometer->m_gauge->m_min = 0;
    m_speedometer->m_gauge->m_max = 200;
    m_speedometer->m_gauge->m_minorStep = 5;
    m_speedometer->m_gauge->m_majorStep = 10;
    m_speedometer->m_gauge->m_maxMinorTick = 200;
    m_speedometer->m_gauge->m_thetaMin = (float)constants::pi * 1.2f;
    m_speedometer->m_gauge->m_thetaMax = -(float)constants::pi * 0.2f;
    m_speedometer->m_gauge->m_needleWidth = 4.0f;
    m_speedometer->m_gauge->m_gamma = 1.0f;
    m_speedometer->m_gauge->m_needleKs = 1000.0f;
    m_speedometer->m_gauge->m_needleKd = 20.0f;
    m_speedometer->m_gauge->setBandCount(0);

    m_manifoldVacuumGauge->m_title = "MANIFOLD PRESSURE";
    m_manifoldVacuumGauge->m_unit = "inHg";
    m_manifoldVacuumGauge->m_precision = 0;
    m_manifoldVacuumGauge->setLocalPosition({ 0, 0 });
    m_manifoldVacuumGauge->m_gauge->m_min = -30;
    m_manifoldVacuumGauge->m_gauge->m_max = 5;
    m_manifoldVacuumGauge->m_gauge->m_minorStep = 1;
    m_manifoldVacuumGauge->m_gauge->m_majorStep = 5;
    m_manifoldVacuumGauge->m_gauge->m_maxMinorTick = 200;
    m_manifoldVacuumGauge->m_gauge->m_thetaMin = (float)constants::pi * 1.2f;
    m_manifoldVacuumGauge->m_gauge->m_thetaMax = -(float)constants::pi * 0.2f;
    m_manifoldVacuumGauge->m_gauge->m_needleWidth = 4.0f;
    m_manifoldVacuumGauge->m_gauge->m_gamma = 1.0f;
    m_manifoldVacuumGauge->m_gauge->m_needleKs = 1000.0f;
    m_manifoldVacuumGauge->m_gauge->m_needleKd = 50.0f;
    m_manifoldVacuumGauge->m_gauge->setBandCount(5);
    m_manifoldVacuumGauge->m_gauge->setBand(
        { m_app->getRed(), -5, -1, 3.0f, 6.0f, shortenAngle, shortenAngle }, 0);
    m_manifoldVacuumGauge->m_gauge->setBand(
        { m_app->getForegroundColor(), -1.0f, 1.0f, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
    m_manifoldVacuumGauge->m_gauge->setBand(
        { m_app->getOrange(), -10, -5, 3.0f, 6.0f, shortenAngle, shortenAngle }, 2);
    m_manifoldVacuumGauge->m_gauge->setBand(
        { m_app->getBlue(), -22, -10, 3.0f, 6.0f, shortenAngle, shortenAngle }, 3);
    m_manifoldVacuumGauge->m_gauge->setBand(
        { m_app->getForegroundColor(), -30, -22, 3.0f, 6.0f, shortenAngle, shortenAngle }, 4);

    // Boost gauge: pressure above atmospheric (the manifold gauge tops out
    // at a few inHg so it cannot show boost on forced-induction engines).
    m_boostGauge->m_title = "BOOST";
    m_boostGauge->m_unit = "psi";
    m_boostGauge->m_precision = 0;
    m_boostGauge->setLocalPosition({ 0, 0 });
    m_boostGauge->m_gauge->m_min = 0;
    m_boostGauge->m_gauge->m_max = 60;
    m_boostGauge->m_gauge->m_minorStep = 5;
    m_boostGauge->m_gauge->m_majorStep = 10;
    m_boostGauge->m_gauge->m_maxMinorTick = INT_MAX;
    m_boostGauge->m_gauge->m_thetaMin = (float)constants::pi * 1.2f;
    m_boostGauge->m_gauge->m_thetaMax = -(float)constants::pi * 0.2f;
    m_boostGauge->m_gauge->m_needleWidth = 4.0f;
    m_boostGauge->m_gauge->m_gamma = 1.0f;
    m_boostGauge->m_gauge->m_needleKs = 1000.0f;
    m_boostGauge->m_gauge->m_needleKd = 50.0f;
    m_boostGauge->m_gauge->setBandCount(4);
    m_boostGauge->m_gauge->setBand(
        { m_app->getBlue(), 0, 15, 3.0f, 6.0f, shortenAngle, shortenAngle }, 0);
    m_boostGauge->m_gauge->setBand(
        { m_app->getForegroundColor(), 15, 30, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
    m_boostGauge->m_gauge->setBand(
        { m_app->getOrange(), 30, 45, 3.0f, 6.0f, shortenAngle, shortenAngle }, 2);
    m_boostGauge->m_gauge->setBand(
        { m_app->getRed(), 45, 60, 3.0f, 6.0f, shortenAngle, shortenAngle }, 3);

    // Exhaust gas temperature (average of the exhaust systems).
    m_egtGauge->m_title = "EGT";
    m_egtGauge->m_unit = "F";
    m_egtGauge->m_precision = 0;
    m_egtGauge->setLocalPosition({ 0, 0 });
    m_egtGauge->m_gauge->m_min = 0;
    m_egtGauge->m_gauge->m_max = 2000;
    m_egtGauge->m_gauge->m_minorStep = 50;
    m_egtGauge->m_gauge->m_majorStep = 200;
    m_egtGauge->m_gauge->m_maxMinorTick = INT_MAX;
    m_egtGauge->m_gauge->m_thetaMin = (float)constants::pi * 1.2f;
    m_egtGauge->m_gauge->m_thetaMax = -(float)constants::pi * 0.2f;
    m_egtGauge->m_gauge->m_needleWidth = 4.0f;
    m_egtGauge->m_gauge->m_gamma = 1.0f;
    m_egtGauge->m_gauge->m_needleKs = 1000.0f;
    m_egtGauge->m_gauge->m_needleKd = 50.0f;
    m_egtGauge->m_gauge->setBandCount(3);
    m_egtGauge->m_gauge->setBand(
        { m_app->getForegroundColor(), 400, 1400, 3.0f, 6.0f, shortenAngle, shortenAngle }, 0);
    m_egtGauge->m_gauge->setBand(
        { m_app->getOrange(), 1400, 1700, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
    m_egtGauge->m_gauge->setBand(
        { m_app->getRed(), 1700, 2000, 3.0f, 6.0f, shortenAngle, shortenAngle }, 2);

    // Exhaust backpressure: modeled turbine inlet pressure above ambient.
    // (Short title: the gauges sit side by side in half-width boxes.)
    m_backpressureGauge->m_title = "BACKPR.";
    m_backpressureGauge->m_unit = "psi";
    m_backpressureGauge->m_precision = 0;
    m_backpressureGauge->setLocalPosition({ 0, 0 });
    m_backpressureGauge->m_gauge->m_min = 0;
    m_backpressureGauge->m_gauge->m_max = 60;
    m_backpressureGauge->m_gauge->m_minorStep = 5;
    m_backpressureGauge->m_gauge->m_majorStep = 10;
    m_backpressureGauge->m_gauge->m_maxMinorTick = INT_MAX;
    m_backpressureGauge->m_gauge->m_thetaMin = (float)constants::pi * 1.2f;
    m_backpressureGauge->m_gauge->m_thetaMax = -(float)constants::pi * 0.2f;
    m_backpressureGauge->m_gauge->m_needleWidth = 4.0f;
    m_backpressureGauge->m_gauge->m_gamma = 1.0f;
    m_backpressureGauge->m_gauge->m_needleKs = 1000.0f;
    m_backpressureGauge->m_gauge->m_needleKd = 50.0f;
    m_backpressureGauge->m_gauge->setBandCount(4);
    m_backpressureGauge->m_gauge->setBand(
        { m_app->getBlue(), 0, 15, 3.0f, 6.0f, shortenAngle, shortenAngle }, 0);
    m_backpressureGauge->m_gauge->setBand(
        { m_app->getForegroundColor(), 15, 30, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
    m_backpressureGauge->m_gauge->setBand(
        { m_app->getOrange(), 30, 45, 3.0f, 6.0f, shortenAngle, shortenAngle }, 2);
    m_backpressureGauge->m_gauge->setBand(
        { m_app->getRed(), 45, 60, 3.0f, 6.0f, shortenAngle, shortenAngle }, 3);

    // Nitrous bottle level (remaining % of the bottle).
    m_nitrousGauge->m_title = "NITROUS";
    m_nitrousGauge->m_unit = "%";
    m_nitrousGauge->m_spaceBeforeUnit = false;
    m_nitrousGauge->m_precision = 0;
    m_nitrousGauge->setLocalPosition({ 0, 0 });
    m_nitrousGauge->m_gauge->m_min = 0;
    m_nitrousGauge->m_gauge->m_max = 100;
    m_nitrousGauge->m_gauge->m_minorStep = 5;
    m_nitrousGauge->m_gauge->m_majorStep = 25;
    m_nitrousGauge->m_gauge->m_maxMinorTick = INT_MAX;
    m_nitrousGauge->m_gauge->m_thetaMin = (float)constants::pi * 1.2f;
    m_nitrousGauge->m_gauge->m_thetaMax = -(float)constants::pi * 0.2f;
    m_nitrousGauge->m_gauge->m_needleWidth = 4.0f;
    m_nitrousGauge->m_gauge->m_gamma = 1.0f;
    m_nitrousGauge->m_gauge->m_needleKs = 1000.0f;
    m_nitrousGauge->m_gauge->m_needleKd = 50.0f;
    m_nitrousGauge->m_gauge->setBandCount(3);
    m_nitrousGauge->m_gauge->setBand(
        { m_app->getRed(), 0, 20, 3.0f, 6.0f, shortenAngle, shortenAngle }, 0);
    m_nitrousGauge->m_gauge->setBand(
        { m_app->getForegroundColor(), 20, 75, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
    m_nitrousGauge->m_gauge->setBand(
        { m_app->getGreen(), 75, 100, 3.0f, 6.0f, shortenAngle, shortenAngle }, 2);

    m_volumetricEffGauge->m_title = "VOLUMETRIC EFF.";
    m_volumetricEffGauge->m_unit = "%";
    m_volumetricEffGauge->m_spaceBeforeUnit = false;
    m_volumetricEffGauge->m_precision = 1;
    m_volumetricEffGauge->setLocalPosition({ 0, 0 });
    m_volumetricEffGauge->m_gauge->m_min = 0;
    m_volumetricEffGauge->m_gauge->m_max = 120;
    m_volumetricEffGauge->m_gauge->m_minorStep = 5;
    m_volumetricEffGauge->m_gauge->m_majorStep = 10;
    m_volumetricEffGauge->m_gauge->m_maxMinorTick = 200;
    m_volumetricEffGauge->m_gauge->m_thetaMin = (float)constants::pi * 1.2f;
    m_volumetricEffGauge->m_gauge->m_thetaMax = -(float)constants::pi * 0.2f;
    m_volumetricEffGauge->m_gauge->m_needleWidth = 4.0f;
    m_volumetricEffGauge->m_gauge->m_gamma = 1.0f;
    m_volumetricEffGauge->m_gauge->m_needleKs = 1000.0f;
    m_volumetricEffGauge->m_gauge->m_needleKd = 50.0f;
    m_volumetricEffGauge->m_gauge->setBandCount(3);
    m_volumetricEffGauge->m_gauge->setBand(
        { m_app->getBlue(), 30, 80, 3.0f, 6.0f, 0.0f, shortenAngle }, 0);
    m_volumetricEffGauge->m_gauge->setBand(
        { m_app->getGreen(), 80, 100, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
    m_volumetricEffGauge->m_gauge->setBand(
        { m_app->getRed(), 100, 120, 3.0f, 6.0f, shortenAngle, -shortenAngle }, 2);

    m_intakeCfmGauge->m_title = "AIR SCFM";
    m_intakeCfmGauge->m_unit = "";
    m_intakeCfmGauge->m_precision = 1;
    m_intakeCfmGauge->setLocalPosition({ 0, 0 });
    m_intakeCfmGauge->m_gauge->m_min = 0;
    m_intakeCfmGauge->m_gauge->m_max = 1200;
    m_intakeCfmGauge->m_gauge->m_minorStep = 20;
    m_intakeCfmGauge->m_gauge->m_majorStep = 100;
    m_intakeCfmGauge->m_gauge->m_maxMinorTick = 1200;
    m_intakeCfmGauge->m_gauge->m_thetaMin = (float)constants::pi * 1.2f;
    m_intakeCfmGauge->m_gauge->m_thetaMax = -(float)constants::pi * 0.2f;
    m_intakeCfmGauge->m_gauge->m_needleWidth = 4.0f;
    m_intakeCfmGauge->m_gauge->m_gamma = 1.0f;
    m_intakeCfmGauge->m_gauge->m_needleKs = 1000.0f;
    m_intakeCfmGauge->m_gauge->m_needleKd = 50.0f;
    m_intakeCfmGauge->m_gauge->setBandCount(0);
    //Set display units
    setUnits();
}

void RightGaugeCluster::destroy() {
    UiElement::destroy();
}

void RightGaugeCluster::update(float dt) {
    m_shiftFlash += dt;
    m_combusionChamberStatus->m_engine = m_engine;
    m_throttleDisplay->m_engine = m_engine;
    m_afrCluster->m_engine = m_engine;
    m_fuelCluster->m_engine = m_engine;
    m_fuelCluster->m_simulator = m_simulator;

    UiElement::update(dt);
}

void RightGaugeCluster::render() {
    drawFrame(m_bounds, 1.0, m_app->getForegroundColor(), m_app->getBackgroundColor());

    const Bounds tachSpeedCluster = m_bounds.verticalSplit(0.5f, 1.0f);
    renderTachSpeedCluster(tachSpeedCluster);

    const Bounds fuelAirCluster = m_bounds.verticalSplit(0.0f, 0.5f);
    renderFuelAirCluster(fuelAirCluster);

    UiElement::render();

    // Drawn after the children so the shift light sits on top of the tach
    // (it follows the tach wherever a custom layout moved it).
    if (m_tachVisible) {
        renderShiftLight(m_tachometer->m_bounds);
    }
}

void RightGaugeCluster::renderShiftLight(const Bounds &tach) {
    const double rpm = std::abs(getRpm());
    const double redlineRpm = units::toRpm(getRedline());
    if (redlineRpm <= 100.0 || rpm < redlineRpm * 0.94) return;

    // Orange from 94% of the redline, a hard red flash from 98.5%.
    const bool hard = (rpm >= redlineRpm * 0.985);
    const ysVector color = hard ? m_app->getRed() : m_app->getOrange();
    const bool flashOn = !hard || (((int)(m_shiftFlash * 14.0)) % 2 == 0);
    if (!flashOn) return;

    drawFrame(tach, 3.0f, color, color, false);

    // LED in the blank top-left corner of the dial. The top ~10% strip of the
    // bounds is the "ENGINE SPEED" title, so stay below it - the corner of
    // the gauge area is empty (the dial is a circle).
    const Bounds dialArea = tach.verticalSplit(0.0f, 0.88f);
    const Bounds led = dialArea.verticalSplit(0.72f, 0.86f)
        .horizontalSplit(0.04f, 0.17f);
    drawBox(led, color);
}

void RightGaugeCluster::setEngine(Engine *engine) {
    m_engine = engine;
}

void RightGaugeCluster::renderTachSpeedCluster(const Bounds &bounds) {
    const Bounds left = bounds.horizontalSplit(0.0f, 0.5f);
    const Bounds right = bounds.horizontalSplit(0.5f, 1.0f);

    // Every element below asks the app for a layout override first: a custom
    // assets/layouts/*.layout file can move it anywhere or hide it.
    const Bounds tach = left.verticalSplit(0.5f, 1.0f);
    m_tachometer->m_bounds = tach;
    m_tachVisible = m_app->resolveDashElement(
        DashElement::Tach, &m_tachometer->m_bounds);
    m_tachometer->setVisible(m_tachVisible);
    m_app->applyDashAccent(DashElement::Tach, m_tachometer);
    m_tachometer->m_gauge->m_value = (float)std::abs(getRpm());

    constexpr float shortenAngle = (float)units::angle(1.0, units::deg);
    const float maxRpm =
        (float)std::ceil(units::toRpm(getRedline() * 1.25) / 1000.0) * 1000.0f;
    const float redline =
        (float)std::ceil(units::toRpm(getRedline()) / 500.0) * 500.0f;
    const float redlineWarning =
        (float)std::floor(units::toRpm(getRedline() * 0.9) / 500.0) * 500.0f;
    m_tachometer->m_gauge->m_max = (int)maxRpm;
    m_tachometer->m_gauge->setBandCount(3);
    m_tachometer->m_gauge->setBand(
        { m_app->getForegroundColor(), 400, 1000, 3.0f, 6.0f }, 0);
    m_tachometer->m_gauge->setBand(
        { m_app->getOrange(), redlineWarning, redline, 3.0f, 6.0f, -shortenAngle, shortenAngle }, 1);
    m_tachometer->m_gauge->setBand(
        { m_app->getRed(), redline, maxRpm, 3.0f, 6.0f, shortenAngle, -shortenAngle }, 2);

    const Bounds speed = left.verticalSplit(0.0f, 0.5f);
    m_speedometer->m_bounds = speed;
    m_speedometer->setVisible(m_app->resolveDashElement(
        DashElement::Speed, &m_speedometer->m_bounds));
    m_app->applyDashAccent(DashElement::Speed, m_speedometer);

    m_speedometer->m_gauge->m_value = (m_speedUnits == "mph") 
        ? (float)units::convert(std::abs(getSpeed()), units::mile / units::hour) 
        : (float)units::convert(std::abs(getSpeed()), units::km / units::hour);


    // Right column: the firing-order display on top, the exhaust sensors
    // (EGT | backpressure) below it and the nitrous bottle level at the
    // bottom.
    const Bounds statusArea = right.verticalSplit(0.66f, 1.0f);
    m_combusionChamberStatus->m_bounds = statusArea;
    m_combusionChamberStatus->setVisible(m_app->resolveDashElement(
        DashElement::Ignition, &m_combusionChamberStatus->m_bounds));
    m_app->applyDashAccent(DashElement::Ignition, m_combusionChamberStatus);

    const Bounds sensorRow = right.verticalSplit(0.33f, 0.66f);
    m_egtGauge->m_bounds = sensorRow.horizontalSplit(0.0f, 0.5f);
    m_egtGauge->setVisible(m_app->resolveDashElement(
        DashElement::Egt, &m_egtGauge->m_bounds));
    m_app->applyDashAccent(DashElement::Egt, m_egtGauge);
    m_backpressureGauge->m_bounds = sensorRow.horizontalSplit(0.5f, 1.0f);
    m_backpressureGauge->setVisible(m_app->resolveDashElement(
        DashElement::Backpressure, &m_backpressureGauge->m_bounds));
    m_app->applyDashAccent(DashElement::Backpressure, m_backpressureGauge);

    m_nitrousGauge->m_bounds = right.verticalSplit(0.0f, 0.33f);
    m_nitrousGauge->setVisible(m_app->resolveDashElement(
        DashElement::Nitrous, &m_nitrousGauge->m_bounds));
    m_app->applyDashAccent(DashElement::Nitrous, m_nitrousGauge);

    // EGT: average exhaust gas temperature (K -> degF).
    double egtK = 0.0;
    int exhaustCount = 0;
    if (m_engine != nullptr) {
        exhaustCount = m_engine->getExhaustSystemCount();
        for (int i = 0; i < exhaustCount; ++i) {
            egtK += m_engine->getExhaustSystem(i)->getSystem()->temperature();
        }
    }
    if (exhaustCount > 0) egtK /= exhaustCount;
    else egtK = 298.15;
    m_egtGauge->m_gauge->m_value =
        (float)((egtK - 273.15) * 9.0 / 5.0 + 32.0);

    // Backpressure: the highest turbine inlet pressure above ambient.
    double backpressure = 0.0;
    if (m_engine != nullptr) {
        for (int i = 0; i < m_engine->getTurbochargerCount(); ++i) {
            Turbocharger *turbo = m_engine->getTurbocharger(i);
            if (turbo == nullptr || !turbo->isEnabled()) continue;
            backpressure = std::fmax(backpressure,
                turbo->getTurbinePressure()
                - units::pressure(1.0, units::atm));
        }
    }
    m_backpressureGauge->m_gauge->m_value =
        (float)units::convert(std::fmax(backpressure, 0.0), units::psi);

    // Nitrous bottle level (% of the bottle left).
    double nitrousPercent = 0.0;
    if (m_engine != nullptr && m_engine->hasNitrous()
        && m_engine->getNitrousCapacity() > 0.0)
    {
        nitrousPercent = 100.0 * m_engine->getNitrousRemaining()
            / m_engine->getNitrousCapacity();
    }
    m_nitrousGauge->m_gauge->m_value = (float)nitrousPercent;
}

void RightGaugeCluster::renderFuelAirCluster(const Bounds &bounds) {
    const Bounds left = bounds.horizontalSplit(0.0f, 0.5f);
    const Bounds right = bounds.horizontalSplit(0.5f, 1.0f);

    const Bounds throttle = left.verticalSplit(0.5f, 1.0f);
    m_throttleDisplay->m_bounds = throttle;
    m_throttleDisplay->setVisible(m_app->resolveDashElement(
        DashElement::Throttle, &m_throttleDisplay->m_bounds));
    m_app->applyDashAccent(DashElement::Throttle, m_throttleDisplay);

    const Bounds fuelSection = left.verticalSplit(0.0f, 0.5f);
    const Bounds afr = fuelSection.horizontalSplit(0.0f, 0.5f);
    m_afrCluster->m_bounds = afr;
    m_afrCluster->setVisible(m_app->resolveDashElement(
        DashElement::Afr, &m_afrCluster->m_bounds));
    m_app->applyDashAccent(DashElement::Afr, m_afrCluster);

    const Bounds fuelConsumption = fuelSection.horizontalSplit(0.5f, 1.0f);
    m_fuelCluster->m_bounds = fuelConsumption;
    m_fuelCluster->setVisible(m_app->resolveDashElement(
        DashElement::Fuel, &m_fuelCluster->m_bounds));
    m_app->applyDashAccent(DashElement::Fuel, m_fuelCluster);

    constexpr double ambientPressure = units::pressure(1.0, units::atm);
    constexpr double ambientTemperature = units::celcius(25.0);

    Grid grid = { 1, 4 };
    const Bounds manifoldVacuum = grid.get(right, 0, 0, 1, 1);
    m_manifoldVacuumGauge->m_bounds = manifoldVacuum;
    m_manifoldVacuumGauge->setVisible(m_app->resolveDashElement(
        DashElement::Manifold, &m_manifoldVacuumGauge->m_bounds));
    m_app->applyDashAccent(DashElement::Manifold, m_manifoldVacuumGauge);

    const Bounds boostBounds = grid.get(right, 0, 1, 1, 1);
    m_boostGauge->m_bounds = boostBounds;
    m_boostGauge->setVisible(m_app->resolveDashElement(
        DashElement::Boost, &m_boostGauge->m_bounds));
    m_app->applyDashAccent(DashElement::Boost, m_boostGauge);
    m_boostGauge->m_gauge->m_value = (float)units::convert(
        std::fmax(getManifoldPressure() - ambientPressure, 0.0), units::psi);

    const double vacuumReading = getManifoldPressureWithUnits(ambientPressure);
    if (m_isAbsolute) {
        m_manifoldVacuumGauge->m_gauge->m_value = static_cast<float>(vacuumReading);
    }
    else {
        m_manifoldVacuumGauge->m_gauge->m_value = (vacuumReading > -0.5)
            ? 0.0f
            : static_cast<float>(vacuumReading);
    }

    const double rpm = std::fmax(getRpm(), 0.0);
    const double theoreticalAirPerRevolution = (m_engine == nullptr)
        ? 0.0
        : 0.5 * (ambientPressure * m_engine->getDisplacement())
            / (constants::R * ambientTemperature);
    const double theoreticalAirPerSecond = theoreticalAirPerRevolution * rpm / 60.0;
    const double actualAirPerSecond = (m_engine == nullptr)
        ? 0.0
        : m_engine->getIntakeFlowRate();
    const double volumetricEfficiency = (std::abs(theoreticalAirPerSecond) < 1E-3)
        ? 0.0
        : (actualAirPerSecond / theoreticalAirPerSecond);

    const Bounds cfmBounds = grid.get(right, 0, 2, 1, 1);
    m_intakeCfmGauge->m_bounds = cfmBounds;
    m_intakeCfmGauge->setVisible(m_app->resolveDashElement(
        DashElement::AirScfm, &m_intakeCfmGauge->m_bounds));
    m_app->applyDashAccent(DashElement::AirScfm, m_intakeCfmGauge);
    m_intakeCfmGauge->m_gauge->m_value =
        (float)units::convert(actualAirPerSecond, units::scfm);

    const Bounds volumetricEfficiencyBounds = grid.get(right, 0, 3, 1, 1);
    m_volumetricEffGauge->m_bounds = volumetricEfficiencyBounds;
    m_volumetricEffGauge->setVisible(m_app->resolveDashElement(
        DashElement::VolEff, &m_volumetricEffGauge->m_bounds));
    m_app->applyDashAccent(DashElement::VolEff, m_volumetricEffGauge);
    m_volumetricEffGauge->m_gauge->m_value = 100.0f * (float)volumetricEfficiency;
}

double RightGaugeCluster::getManifoldPressureWithUnits(double ambientPressure) {
    if (m_pressureUnits == "inHg") {
        return units::convert(std::fmin(getManifoldPressure() - ambientPressure, 0.0), units::inHg);
    }
    else if (m_pressureUnits == "kPa") {
        return units::convert(getManifoldPressure(), units::kPa);
    }
    else if (m_pressureUnits == "mbar") {
        return units::convert(getManifoldPressure(), units::mbar);
    }
    else if (m_pressureUnits == "bar") {
        return units::convert(getManifoldPressure(), units::bar);
    }
    else if (m_pressureUnits == "psi") {
        return units::convert(std::fmin(getManifoldPressure() - ambientPressure, 0.0), units::psi);
    }
    else {
        return units::convert(std::fmin(getManifoldPressure() - ambientPressure, 0.0), units::inHg);
    }
}

double RightGaugeCluster::getRpm() const {
    return (m_engine != nullptr)
        ? m_engine->getRpm()
        : 0;
}

double RightGaugeCluster::getRedline() const {
    return (m_engine != nullptr)
        ? m_engine->getRedline()
        : 0;
}

double RightGaugeCluster::getSpeed() const {
    return (m_simulator->getVehicle() != nullptr)
        ? m_simulator->getVehicle()->getSpeed()
        : 0;
}

double RightGaugeCluster::getManifoldPressure() const {
    return (m_engine != nullptr)
        ? m_engine->getManifoldPressure()
        : units::pressure(1.0, units::atm);
}

void RightGaugeCluster::setUnits() {
    constexpr float shortenAngle = (float)units::angle(1.0, units::deg);

    m_speedometer->m_unit = (m_speedUnits == "mph")
        ? "mph"
        : "kph";

    if (m_pressureUnits == "kPa") {
        m_isAbsolute = true;

        m_manifoldVacuumGauge->m_unit = "kPa";
        m_manifoldVacuumGauge->m_gauge->m_min = 0;
        m_manifoldVacuumGauge->m_gauge->m_max = 110;
        m_manifoldVacuumGauge->m_gauge->m_minorStep = 5;
        m_manifoldVacuumGauge->m_gauge->m_majorStep = 10;
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getRed(), 110, 90, 3.0f, 6.0f, shortenAngle, shortenAngle }, 0);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getForegroundColor(), -1.0f, 1.0f, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getOrange(), 30, 40, 3.0f, 6.0f, shortenAngle, shortenAngle }, 2);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getBlue(), 15, 29, 3.0f, 6.0f, shortenAngle, shortenAngle }, 3);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getForegroundColor(), 0, 14, 3.0f, 6.0f, shortenAngle, shortenAngle }, 4);
    }
    else if (m_pressureUnits == "mbar") {
        m_isAbsolute = true;

        m_manifoldVacuumGauge->m_unit = "mbar";
        m_manifoldVacuumGauge->m_gauge->m_min = 0;
        m_manifoldVacuumGauge->m_gauge->m_max = 1100;
        m_manifoldVacuumGauge->m_gauge->m_minorStep = 50;
        m_manifoldVacuumGauge->m_gauge->m_majorStep = 100;
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getRed(), 1100, 900, 3.0f, 6.0f, shortenAngle, shortenAngle }, 0);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getForegroundColor(), -1.0f, 1.0f, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getOrange(), 300, 400, 3.0f, 6.0f, shortenAngle, shortenAngle }, 2);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getBlue(), 150, 290, 3.0f, 6.0f, shortenAngle, shortenAngle }, 3);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getForegroundColor(), 0, 140, 3.0f, 6.0f, shortenAngle, shortenAngle }, 4);
    }
    else if (m_pressureUnits == "bar") {
        m_isAbsolute = true;

        m_manifoldVacuumGauge->m_unit = "bar";
        m_manifoldVacuumGauge->m_gauge->m_min = 0;
        m_manifoldVacuumGauge->m_gauge->m_max = 1.1f;
        m_manifoldVacuumGauge->m_gauge->m_minorStep = 1;
        m_manifoldVacuumGauge->m_gauge->m_majorStep = 1;
        m_manifoldVacuumGauge->m_precision = 2;

        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getRed(), 0.8f, 1.1f, 3.0f, 6.0f, shortenAngle, shortenAngle }, 0);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getForegroundColor(), -1.0f, 1.0f, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getOrange(), 0.3f, 0.5f, 3.0f, 6.0f, shortenAngle, shortenAngle }, 2);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getBlue(), 0.15f, 0.29f, 3.0f, 6.0f, shortenAngle, shortenAngle }, 3);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getForegroundColor(), 0, 0.14f, 3.0f, 6.0f, shortenAngle, shortenAngle }, 4);
    }
    else if (m_pressureUnits == "psi") {
        m_isAbsolute = false;

        m_manifoldVacuumGauge->m_unit = "psi";
        m_manifoldVacuumGauge->m_gauge->m_min = -15;
        m_manifoldVacuumGauge->m_gauge->m_max = 3;
        m_manifoldVacuumGauge->m_gauge->m_minorStep = 1;
        m_manifoldVacuumGauge->m_gauge->m_majorStep = 5;
        m_manifoldVacuumGauge->m_precision = 1;
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getRed(), -4, 1, 3.0f, 6.0f, shortenAngle, shortenAngle }, 0);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getForegroundColor(), -1.0f, 1.0f, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getOrange(), -7, -4, 3.0f, 6.0f, shortenAngle, shortenAngle }, 2);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getBlue(), -12, -7, 3.0f, 6.0f, shortenAngle, shortenAngle }, 3);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getForegroundColor(), -15, -12, 3.0f, 6.0f, shortenAngle, shortenAngle }, 4);
    }
    else {
        m_isAbsolute = false;

        m_manifoldVacuumGauge->m_unit = "inHg";
        m_manifoldVacuumGauge->m_gauge->m_min = -30;
        m_manifoldVacuumGauge->m_gauge->m_max = 5;
        m_manifoldVacuumGauge->m_gauge->m_minorStep = 1;
        m_manifoldVacuumGauge->m_gauge->m_majorStep = 5;
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getRed(), -5, -1, 3.0f, 6.0f, shortenAngle, shortenAngle }, 0);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getForegroundColor(), -1.0f, 1.0f, 3.0f, 6.0f, shortenAngle, shortenAngle }, 1);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getOrange(), -10, -5, 3.0f, 6.0f, shortenAngle, shortenAngle }, 2);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getBlue(), -22, -10, 3.0f, 6.0f, shortenAngle, shortenAngle }, 3);
        m_manifoldVacuumGauge->m_gauge->setBand(
            { m_app->getForegroundColor(), -30, -22, 3.0f, 6.0f, shortenAngle, shortenAngle }, 4);
    }
}
