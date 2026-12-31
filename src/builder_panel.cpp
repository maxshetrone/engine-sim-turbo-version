#include "../include/builder_panel.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace {

struct BuilderParamDef {
    const char *id;
    const char *name;
    const char *unit;
    const char *group;
    const char *desc;      // what the value is
    const char *higher;    // what a higher value does
    const char *lower;     // what a lower value does
    float def, min, max, step;
    int upgrade;           // -1 = unlocked, else CareerUp...
    const char *oldText;   // exact stock script text (numeric params)
    const char *fmt;       // replacement format with %g
    const char *const *options;    // enum option names (or nullptr)
    const int *optionUpgrades;     // upgrade needed per option
    int optionCount;
};

const char *kTurboSystemNames[] = {
    "SINGLE TURBO", "TWIN-SCROLL", "VGT", "SEQUENTIAL", "COMPOUND", "TWINCHARGED"
};
const int kTurboSystemUpgrades[] = {
    CareerUpTurbo, CareerUpTwinScroll, CareerUpVgt,
    CareerUpSequential, CareerUpCompound, CareerUpTwincharged
};

#define NUM(id, name, unit, group, desc, higher, lower, def, mn, mx, step, up, oldText, fmt) \
    { id, name, unit, group, desc, higher, lower, def, mn, mx, step, up, oldText, fmt, nullptr, nullptr, 0 }

const BuilderParamDef kParams[] = {
    // --- BOTTOM END ---------------------------------------------------------
    NUM("bore", "BORE", "mm", "BOTTOM END",
        "Cylinder diameter.",
        "Bigger cylinders: more torque and power across the rev range, the mid-range grows the most. Heavier parts and more friction cost a little top end.",
        "Smaller cylinders: less torque down low, but lighter parts and less friction - it revs a touch easier.",
        81.0f, 66.0f, 96.0f, 1.0f, -1,
        "label bore(81 * units.mm)", "label bore(%g * units.mm)"),
    NUM("stroke", "STROKE", "mm", "BOTTOM END",
        "How far the piston travels up and down.",
        "Longer stroke: more displacement and low/mid-range torque (the power band moves down), but piston speed limits the redline.",
        "Shorter stroke: less low-end torque, but the engine revs higher - the power band moves up.",
        87.2f, 70.0f, 110.0f, 0.2f, -1,
        "label stroke(87.2 * units.mm)", "label stroke(%g * units.mm)"),
    NUM("rod_length", "ROD LENGTH", "in", "BOTTOM END",
        "Length of the connecting rod.",
        "Longer rods: the piston dwells longer at TDC - a little more top-end power, gentler on the bore.",
        "Shorter rods: punchier mid-range, but more side load on the piston.",
        5.43f, 4.5f, 6.5f, 0.05f, -1,
        "label rod_length(5.430 * units.inch)", "label rod_length(%g * units.inch)"),
    NUM("compression_height", "COMPRESSION HEIGHT", "in", "BOTTOM END",
        "Piston height from the wrist pin to the crown - it sets the deck height.",
        "Taller piston: raises the deck height - more squish area, slightly better burn.",
        "Shorter piston: pulls the crown down - more clearance, a touch less compression.",
        1.0f, 0.7f, 1.5f, 0.02f, -1,
        "label compression_height(1.0 * units.inch)", "label compression_height(%g * units.inch)"),
    NUM("chamber_volume", "CHAMBER VOLUME", "cc", "BOTTOM END",
        "The volume left above the piston at top dead centre - this is the compression ratio.",
        "Bigger chamber: LOWER compression - safe for big boost, less power off-boost.",
        "Smaller chamber: HIGHER compression - more power everywhere, but knock risk on boost.",
        41.6f, 25.0f, 70.0f, 0.5f, -1,
        "input chamber_volume: 41.6 * units.cc;", "input chamber_volume: %g * units.cc;"),
    // --- HEAD & FUEL --------------------------------------------------------
    NUM("redline", "REDLINE", "rpm", "HEAD & FUEL",
        "The rpm the engine is rated to.",
        "Higher redline: peak power moves up the rev range (power = torque x rpm) if the engine can breathe there.",
        "Lower redline: safer, but the rev range (and the power band) ends sooner.",
        8400, 5500, 12000, 100, -1,
        "redline: 8400 * units.rpm,", "redline: %g * units.rpm,"),
    NUM("rev_limit", "REV LIMIT", "rpm", "HEAD & FUEL",
        "Where the ignition cuts to protect the engine (keep it above the redline).",
        "Higher: you can over-rev a little longer - no power gain, more risk.",
        "Lower: the limiter cuts in earlier - protects the engine, cuts the top end.",
        9400, 6000, 14000, 100, -1,
        "rev_limit: 9400 * units.rpm,", "rev_limit: %g * units.rpm,"),
    NUM("turbulence", "TURBULENCE", "", "HEAD & FUEL",
        "How fast the fuel burns in the cylinder.",
        "More turbulence: faster, more complete burn - more mid-range and top-end power until it knocks.",
        "Less turbulence: slower burn, softer throttle response, less peak power.",
        2.5f, 1.0f, 5.0f, 0.1f, -1,
        "max_turbulence_effect: 2.5,", "max_turbulence_effect: %g,"),
    NUM("burn_eff", "BURN EFFICIENCY", "", "HEAD & FUEL",
        "The most fuel energy the cylinder can turn into power each cycle.",
        "Higher: more of the fuel becomes power - more torque at every rpm.",
        "Lower: fuel is wasted as heat - less power for the same air.",
        0.75f, 0.5f, 0.95f, 0.01f, -1,
        "max_burning_efficiency: 0.75", "max_burning_efficiency: %g"),
    // --- INTAKE -------------------------------------------------------------
    NUM("intake_flow", "INTAKE FLOW", "k_carb", "INTAKE",
        "How much air the throttle body can pass.",
        "More flow: the engine breathes easier - peak power climbs at high rpm.",
        "Less flow: strangled top end, a little more low-end air velocity.",
        800, 200, 3000, 25, -1,
        "intake_flow_rate: k_carb(800.0),", "intake_flow_rate: k_carb(%g),"),
    NUM("runner_length", "RUNNER LENGTH", "in", "INTAKE",
        "Length of the intake runners.",
        "Longer runners: the torque peak moves lower - more low/mid-range grunt.",
        "Shorter runners: the torque peak moves higher - more top-end power.",
        7.0f, 3.0f, 16.0f, 0.5f, -1,
        "runner_length: 7.0 * units.inch,", "runner_length: %g * units.inch,"),
    NUM("plenum_volume", "PLENUM VOLUME", "L", "INTAKE",
        "Size of the intake plenum chamber.",
        "Bigger plenum: steadier pressure - slightly better flow at high rpm.",
        "Smaller plenum: quicker throttle response, less volume to fill.",
        1.325f, 0.4f, 5.0f, 0.05f, -1,
        "plenum_volume: 1.325 * units.L,", "plenum_volume: %g * units.L,"),
    // --- EXHAUST ------------------------------------------------------------
    NUM("primary_tube_length", "HEADER PRIMARY", "in", "EXHAUST",
        "Length of the exhaust primary tubes.",
        "Longer primaries: better low-rpm scavenging - more low/mid-range torque.",
        "Shorter primaries: better top-end scavenging - more high-rpm power.",
        10.0f, 4.0f, 30.0f, 0.5f, -1,
        "primary_tube_length: 10.0 * units.inch,", "primary_tube_length: %g * units.inch,"),
    NUM("exhaust_flow", "EXHAUST FLOW", "k_carb", "EXHAUST",
        "How much the exhaust system flows out the tailpipe.",
        "More flow: less backpressure - more power up top, especially on boost.",
        "Less flow: backpressure kills the top end.",
        1000, 200, 4000, 50, -1,
        "outlet_flow_rate: k_carb(1000.0),", "outlet_flow_rate: k_carb(%g),"),
    NUM("exhaust_volume", "EXHAUST VOLUME", "L", "EXHAUST",
        "Volume of the exhaust system (the muffler).",
        "Bigger volume: quieter, smoother flow.",
        "Smaller volume: louder, more pulse energy.",
        100.0f, 20.0f, 300.0f, 5.0f, -1,
        "volume: 100.0 * units.L", "volume: %g * units.L"),
    // --- CAR ----------------------------------------------------------------
    NUM("car_mass", "CAR MASS", "lb", "CAR",
        "The weight of the car.",
        "Heavier: slower off the line, but more traction - the launch can get quicker.",
        "Lighter: quicker acceleration and braking.",
        2400, 1400, 4200, 50, -1,
        "mass: 2400 * units.lb,", "mass: %g * units.lb,"),
    NUM("final_drive", "FINAL DRIVE", "", "CAR",
        "The final drive ratio in the differential.",
        "Higher ratio: harder acceleration through the gears, lower top speed.",
        "Lower ratio: higher top speed, lazier acceleration.",
        3.55f, 2.4f, 5.5f, 0.05f, -1,
        "diff_ratio: 3.55,", "diff_ratio: %g,"),
    // --- BOOST (upgrades gate these) ----------------------------------------
    { "turbo_system", "TURBO SYSTEM", "", "BOOST",
      "Which forced induction setup the engine runs.",
      "Use [-] / [+] to cycle through the systems you have unlocked.",
      "TURBO BOOST = 0 removes the turbo entirely.",
      0.0f, 0.0f, 5.0f, 1.0f, CareerUpTurbo,
      nullptr, nullptr, kTurboSystemNames, kTurboSystemUpgrades, 6 },
    NUM("turbo_boost", "TURBO BOOST", "bar", "BOOST",
        "Maximum boost the turbocharger may make (0 = no turbo).",
        "More boost: a lot more power through the mid-range and top end - watch the knock and the redline.",
        "Less boost: safer and softer - the power band flattens.",
        0.6f, 0.0f, 1.6f, 0.05f, CareerUpTurbo, nullptr, nullptr),
    NUM("turbo_spool_start", "TURBO SPOOL START", "rpm", "BOOST",
        "Where the turbo starts to build boost.",
        "Higher: boost starts later - lazy low end, less stress low down.",
        "Lower: boost starts earlier - more mid-range, watch for surge.",
        2000, 800, 5000, 100, CareerUpTurbo, nullptr, nullptr),
    NUM("turbo_spool_full", "TURBO SPOOL FULL", "rpm", "BOOST",
        "Where the turbo reaches full boost.",
        "Higher: a longer, smoother spool - full boost arrives later.",
        "Lower: full boost arrives sooner - a harder mid-range hit.",
        5500, 2000, 9000, 100, CareerUpTurbo, nullptr, nullptr),
    NUM("supercharger_boost", "SUPERCHARGER BOOST", "bar", "BOOST",
        "Maximum boost of the belt-driven supercharger (0 = none).",
        "More boost: instant power right off idle (no lag) - and a lot of heat.",
        "Less boost: milder everywhere.",
        0.0f, 0.0f, 1.0f, 0.05f, CareerUpSupercharger, nullptr, nullptr),
    NUM("nitrous", "NITROUS", "0/1", "BOOST",
        "Nitrous oxide injection at full throttle (0 = off, 1 = on).",
        "1 = a big torque bump while the bottle lasts, and it cools the charge.",
        "0 = no bottle fitted.",
        0.0f, 0.0f, 1.0f, 1.0f, CareerUpNitrous, nullptr, nullptr),
    NUM("water_meth", "WATER-METH", "0/1", "BOOST",
        "Water-methanol injection (0 = off, 1 = on): cools the charge on boost.",
        "1 = cooler charge, more boost is safe - it uses a tank.",
        "0 = no kit fitted.",
        0.0f, 0.0f, 1.0f, 1.0f, CareerUpWaterMeth, nullptr, nullptr)
};

#undef NUM

const int kParamCount = (int)(sizeof(kParams) / sizeof(kParams[0]));

// v2.2.0: CAR 2 (HONDA B20 STROKER) - its own defaults and the stock script
// text its values replace. Anything not listed falls back to the CAR 1 values.
struct BuilderCarOverride {
    const char *id;
    float def;
    const char *oldText;
};

const BuilderCarOverride kCar2Overrides[] = {
    { "bore", 84.0f, "label bore(84 * units.mm)" },
    { "stroke", 89.0f, "label stroke(89 * units.mm)" },
    { "chamber_volume", 45.0f, "input chamber_volume: 45.0 * units.cc;" },
    { "redline", 8000, "redline: 8000 * units.rpm," },
    { "rev_limit", 9000, "rev_limit: 9000 * units.rpm," },
    { "intake_flow", 900, "intake_flow_rate: k_carb(900.0)," },
    { "runner_length", 6.5f, "runner_length: 6.5 * units.inch," },
    { "plenum_volume", 1.5f, "plenum_volume: 1.5 * units.L," },
    { "exhaust_flow", 1100, "outlet_flow_rate: k_carb(1100.0)," },
    { "car_mass", 2600, "mass: 2600 * units.lb," },
    { "final_drive", 3.8f, "diff_ratio: 3.8," }
};

const BuilderCarOverride *CarOverride(int car, const char *id) {
    if (car != 1) return nullptr;
    for (const BuilderCarOverride &o : kCar2Overrides) {
        if (std::string(o.id) == id) return &o;
    }
    return nullptr;
}

float CarDefault(int car, int index) {
    const BuilderCarOverride *o = CarOverride(car, kParams[index].id);
    return o ? o->def : kParams[index].def;
}

const char *CarOldText(int car, int index) {
    const BuilderCarOverride *o = CarOverride(car, kParams[index].id);
    return (o != nullptr && o->oldText != nullptr) ? o->oldText : kParams[index].oldText;
}

int ParamIndex(const char *id) {
    for (int i = 0; i < kParamCount; ++i) {
        if (std::string(kParams[i].id) == id) return i;
    }
    return -1;
}

// The forced induction part of the script, built from the BOOST values and
// inserted right after the redline line inside engine engine(...).
std::string BuildBoostBlock(
    float system, float turboBoost, float spoolStart, float spoolFull,
    float superBoost, float nitrous, float waterMeth)
{
    std::string out;
    char buf[1024];
    const int sys = (int)(system + 0.5f);

    if (turboBoost > 0.0f) {
        switch (sys) {
            case 1:
                snprintf(buf, sizeof(buf), "        turbocharger: turbocharger(enabled: true, twin_scroll: true, max_boost: %g * units.bar, spool_start_rpm: %g * units.rpm, spool_full_rpm: %g * units.rpm),\n", turboBoost, spoolStart, spoolFull);
                out += buf;
                break;
            case 2:
                snprintf(buf, sizeof(buf), "        turbocharger: turbocharger(enabled: true, variable_geometry: true, max_boost: %g * units.bar, spool_start_rpm: %g * units.rpm, spool_full_rpm: %g * units.rpm),\n", turboBoost, spoolStart, spoolFull);
                out += buf;
                break;
            case 3:
                snprintf(buf, sizeof(buf), "        sequential_turbo: sequential_turbo(primary: turbocharger(enabled: true, max_boost: 0.40 * units.bar, spool_start_rpm: 1100 * units.rpm, spool_full_rpm: 3200 * units.rpm), secondary: turbocharger(enabled: true, max_boost: %g * units.bar, spool_start_rpm: 2800 * units.rpm, spool_full_rpm: 5800 * units.rpm), transition_rpm: 4600 * units.rpm),\n", turboBoost);
                out += buf;
                break;
            case 4:
                snprintf(buf, sizeof(buf), "        compound_turbo: compound_turbo(low_pressure: turbocharger(enabled: true, max_boost: 0.45 * units.bar, spool_start_rpm: 1400 * units.rpm, spool_full_rpm: 4000 * units.rpm), high_pressure: turbocharger(enabled: true, max_boost: %g * units.bar, spool_start_rpm: 2200 * units.rpm, spool_full_rpm: 6200 * units.rpm)),\n", turboBoost);
                out += buf;
                break;
            case 5:
                snprintf(buf, sizeof(buf), "        twincharged: twincharged(supercharger: supercharger(enabled: true, type: \"twin-screw\", max_boost: 0.30 * units.bar, boost_start_rpm: 1000 * units.rpm, boost_full_rpm: 3800 * units.rpm, bypass_valve: 1.0, bypass_start_rpm: 3000 * units.rpm, bypass_full_rpm: 4400 * units.rpm), turbocharger: turbocharger(enabled: true, max_boost: %g * units.bar, spool_start_rpm: %g * units.rpm, spool_full_rpm: %g * units.rpm)),\n", turboBoost, spoolStart, spoolFull);
                out += buf;
                break;
            default:
                snprintf(buf, sizeof(buf), "        turbocharger: turbocharger(enabled: true, max_boost: %g * units.bar, spool_start_rpm: %g * units.rpm, spool_full_rpm: %g * units.rpm),\n", turboBoost, spoolStart, spoolFull);
                out += buf;
                break;
        }
    }

    if (superBoost > 0.0f && sys != 5) {
        snprintf(buf, sizeof(buf), "        supercharger: supercharger(enabled: true, type: \"roots\", max_boost: %g * units.bar, boost_start_rpm: 1000 * units.rpm, boost_full_rpm: 5000 * units.rpm),\n", superBoost);
        out += buf;
    }

    if (nitrous > 0.5f) {
        out += "        nitrous: nitrous(bottle_mass: 2.0 * units.kg, flow_rate: 0.02, cooling: 25.0),\n";
    }
    if (waterMeth > 0.5f) {
        out += "        water_meth: water_meth(enabled: true, start_boost: 0.40 * units.bar, full_boost: 0.80 * units.bar, cooling: 35.0, tank_capacity: 4.0 * units.L, spray_rate: 0.25 * units.L / units.minute),\n";
    }

    return out;
}

} // anonymous namespace

BuilderPanel::BuilderPanel() {
    m_selected = 0;
    m_scrollRow = 0;
    m_selectedVisible = 0;
    m_statusError = false;
    m_rowHeight = 60.0f;
    for (int i = 0; i < kParamCount; ++i) m_values.push_back(kParams[i].def);
}

BuilderPanel::~BuilderPanel() {
    /* void */
}

void BuilderPanel::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);
}

void BuilderPanel::update(float dt) {
    m_mouseBounds = m_bounds;
    UiElement::update(dt);
}

void BuilderPanel::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}

void BuilderPanel::setStatus(const std::string &message, bool error) {
    m_status = message;
    m_statusError = error;
}

void BuilderPanel::setResult(const std::string &message, bool error) {
    setStatus(message, error);
}

void BuilderPanel::open() {
    // The stock script is the template the builder patches.
    m_stockText.clear();
    {
        std::ifstream in(m_app->getCareerStockPath());
        if (in.is_open()) {
            std::ostringstream ss;
            ss << in.rdbuf();
            m_stockText = ss.str();
        }
    }

    m_values.resize((size_t)kParamCount);
    const int car = m_app->getCareerCar();
    const std::string prefix = m_app->getCareerCarPrefix();
    for (int i = 0; i < kParamCount; ++i) {
        float v = m_app->getCareerTune(prefix + kParams[i].id, CarDefault(car, i));
        if (v < kParams[i].min) v = kParams[i].min;
        if (v > kParams[i].max) v = kParams[i].max;
        m_values[i] = v;
    }

    m_scrollRow = 0;
    m_status.clear();
    m_statusError = false;
}

std::string BuilderPanel::formatValue(int index) const {
    const BuilderParamDef &p = kParams[index];
    char buf[64];
    if (p.options != nullptr) {
        int opt = (int)(m_values[index] + 0.5f);
        if (opt < 0) opt = 0;
        if (opt >= p.optionCount) opt = p.optionCount - 1;
        return p.options[opt];
    }
    snprintf(buf, sizeof(buf), "%g", m_values[index]);
    std::string s(buf);
    if (p.unit[0] != '\0') {
        s += " ";
        s += p.unit;
    }
    return s;
}

void BuilderPanel::buildScript() {
    m_scriptText = m_stockText;

    const int car = m_app->getCareerCar();
    for (int i = 0; i < kParamCount; ++i) {
        const BuilderParamDef &p = kParams[i];
        const char *oldText = CarOldText(car, i);   // v2.2.0: per-car stock text
        if (oldText == nullptr) continue;   // BOOST values: see below
        const std::string oldStr(oldText);
        const size_t pos = m_scriptText.find(oldStr);
        if (pos == std::string::npos) continue;
        char buf[256];
        snprintf(buf, sizeof(buf), p.fmt, m_values[i]);
        m_scriptText.replace(pos, oldStr.size(), buf);
    }

    // Forced induction block right after the redline line.
    auto value = [this](const char *id) {
        const int i = ParamIndex(id);
        return (i >= 0) ? m_values[i] : 0.0f;
    };
    const std::string boost = BuildBoostBlock(
        value("turbo_system"), value("turbo_boost"), value("turbo_spool_start"),
        value("turbo_spool_full"), value("supercharger_boost"), value("nitrous"),
        value("water_meth"));
    if (!boost.empty()) {
        const size_t rl = m_scriptText.find("redline: ");
        if (rl != std::string::npos) {
            const size_t lineEnd = m_scriptText.find('\n', rl);
            if (lineEnd != std::string::npos) m_scriptText.insert(lineEnd + 1, boost);
        }
    }
}

void BuilderPanel::adjust(int index, float direction) {
    if (index < 0 || index >= kParamCount) return;
    const BuilderParamDef &p = kParams[index];

    if (p.upgrade >= 0 && !m_app->isUpgradeOwned(p.upgrade)) {
        setStatus(std::string("LOCKED: ") + p.name + " - BUY THE "
            + m_app->getUpgradeInfo(p.upgrade).name + " IN THE GARAGE", true);
        return;
    }

    if (p.options != nullptr) {
        int opt = (int)(m_values[index] + 0.5f);
        for (int tries = 0; tries < p.optionCount; ++tries) {
            opt = (opt + (direction > 0.0f ? 1 : -1) + p.optionCount) % p.optionCount;
            const int need = p.optionUpgrades[opt];
            if (need < 0 || m_app->isUpgradeOwned(need)) break;
            setStatus(std::string("LOCKED: ") + p.options[opt] + " - BUY THE "
                + m_app->getUpgradeInfo(need).name + " IN THE GARAGE", true);
        }
        m_values[index] = (float)opt;
    }
    else {
        float v = m_values[index] + direction * p.step;
        if (v < p.min) v = p.min;
        if (v > p.max) v = p.max;
        m_values[index] = v;
    }

    m_app->setCareerTune(m_app->getCareerCarPrefix() + p.id, m_values[index]);
    setStatus(std::string(p.name) + ": " + formatValue(index), false);
}

void BuilderPanel::layout() {
    const Bounds inner = m_bounds.inset(14.0f);
    const Bounds topBar = inner.verticalSplit(0.94f, 1.0f);

    m_backButton = topBar.horizontalSplit(0.915f, 1.0f).inset(4.0f);
    m_resetButton = topBar.horizontalSplit(0.78f, 0.91f).inset(4.0f);
    m_applyButton = topBar.horizontalSplit(0.56f, 0.775f).inset(4.0f);

    const Bounds body = inner.verticalSplit(0.125f, 0.935f);
    m_listBounds = body.horizontalSplit(0.0f, 0.56f).inset(4.0f);
    m_detailBounds = body.horizontalSplit(0.565f, 1.0f).inset(4.0f);
}

int BuilderPanel::visibleRows() const {
    const float h = m_listBounds.height() - 8.0f;
    const int n = (int)(h / m_rowHeight);
    return (n > 1) ? n : 1;
}

float BuilderPanel::drawWrapped(
    const std::string &text, Bounds bounds, float fontHeight,
    float lineHeight, const ysVector &color)
{
    m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(color));
    const float maxWidth = bounds.width();
    float y = bounds.top();

    std::string line, word;
    auto flushLine = [&]() {
        if (line.empty()) return;
        Bounds b(bounds.left(), bounds.right(), y - lineHeight, y);
        drawAlignedText(line, b, fontHeight, Bounds::lm, Bounds::lm);
        y -= lineHeight;
        line.clear();
    };
    auto pushWord = [&]() {
        if (word.empty()) return;
        const std::string candidate = line.empty() ? word : (line + " " + word);
        if (!line.empty()
            && m_app->getTextRenderer()->CalculateWidth(candidate, fontHeight) > maxWidth)
        {
            flushLine();
            line = word;
        }
        else {
            line = candidate;
        }
        word.clear();
    };

    for (size_t i = 0; i <= text.size(); ++i) {
        const char c = (i < text.size()) ? text[i] : ' ';
        if (c == '\n') { pushWord(); flushLine(); y -= lineHeight * 0.4f; }
        else if (c == ' ') pushWord();
        else word += c;
    }
    pushWord();
    flushLine();

    m_app->getTextRenderer()->SetColor(
        ysColor::linearToSrgb(m_app->getForegroundColor()));
    return y;
}

void BuilderPanel::render() {
    drawFrame(m_bounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
    layout();

    const Bounds inner = m_bounds.inset(14.0f);
    const float rowH = m_rowHeight;

    // --- Top bar -------------------------------------------------------------
    {
        const Bounds topBar = inner.verticalSplit(0.94f, 1.0f);
        const float fh = topBar.height() * 0.42f;
        drawAlignedText("ENGINE BUILDER  -  " + m_app->getCareerCarName(),
            topBar.horizontalSplit(0.0f, 0.55f).inset(6.0f), fh, Bounds::lm, Bounds::lm);

        auto button = [this, fh](const Bounds &b, const std::string &label) {
            drawFrame(b, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
            drawCenteredText(label, b, fh * 0.85f, Bounds::center);
        };
        button(m_applyButton, "APPLY & TEST");
        button(m_resetButton, "RESET ALL");
        button(m_backButton, "BACK");
    }

    // --- Parameter list ------------------------------------------------------
    {
        drawFrame(m_listBounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
        const int vis = visibleRows();
        if (m_selected < m_scrollRow) m_scrollRow = m_selected;
        if (m_selected > m_scrollRow + vis - 1) m_scrollRow = m_selected - vis + 1;
        if (m_scrollRow < 0) m_scrollRow = 0;
        if (m_scrollRow > kParamCount - vis) m_scrollRow = kParamCount - vis;
        if (m_scrollRow < 0) m_scrollRow = 0;

        for (int i = 0; i < vis; ++i) {
            const int index = m_scrollRow + i;
            if (index >= kParamCount) break;
            const BuilderParamDef &p = kParams[index];

            const float yTop = m_listBounds.top() - 4.0f - i * rowH;
            const float yBottom = yTop - rowH;
            const Bounds row(m_listBounds.left() + 4.0f, m_listBounds.right() - 4.0f,
                yBottom + 2.0f, yTop - 2.0f);

            const bool selected = (index == m_selected);
            const bool owned = (p.upgrade < 0) || m_app->isUpgradeOwned(p.upgrade);

            ysVector border = mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.25f);
            if (selected) border = m_app->getHightlight1Color();
            else if (owned) border = m_app->getForegroundColor();
            drawFrame(row, selected ? 2.0f : 1.0f, border, m_app->getBackgroundColor());

            drawAlignedText(p.name,
                row.horizontalSplit(0.0f, 0.54f).verticalSplit(0.42f, 1.0f).inset(4.0f),
                17.0f, Bounds::lm, Bounds::lm);
            drawAlignedText(p.group,
                row.horizontalSplit(0.0f, 0.54f).verticalSplit(0.0f, 0.42f).inset(4.0f),
                10.0f, Bounds::lm, Bounds::lm);

            const Bounds minusBox = row.horizontalSplit(0.57f, 0.65f).inset(8.0f);
            const Bounds plusBox = row.horizontalSplit(0.91f, 0.99f).inset(8.0f);
            const Bounds valueBox = row.horizontalSplit(0.65f, 0.91f).inset(4.0f);

            drawFrame(minusBox, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
            drawCenteredText("-", minusBox, 16.0f, Bounds::center);
            drawFrame(plusBox, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
            drawCenteredText("+", plusBox, 16.0f, Bounds::center);

            if (owned) {
                drawCenteredText(formatValue(index), valueBox, 15.0f, Bounds::center);
            }
            else {
                m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(
                    mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.45f)));
                drawCenteredText("LOCKED", valueBox, 13.0f, Bounds::center);
                m_app->getTextRenderer()->SetColor(
                    ysColor::linearToSrgb(m_app->getForegroundColor()));
            }
        }
    }

    // --- Detail panel: what the selected value is / does ----------------------
    {
        drawFrame(m_detailBounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
        const BuilderParamDef &p = kParams[m_selected];
        const Bounds d = m_detailBounds.inset(16.0f);
        float y = d.top();

        drawAlignedText(p.name, Bounds(d.left(), d.right(), y - 32.0f, y), 25.0f, Bounds::lm, Bounds::lm);
        y -= 44.0f;
        drawAlignedText("VALUE: " + formatValue(m_selected),
            Bounds(d.left(), d.right(), y - 22.0f, y), 15.0f, Bounds::lm, Bounds::lm);
        y -= 34.0f;

        y = drawWrapped("WHAT IT IS: " + std::string(p.desc),
            Bounds(d.left(), d.right(), y - 400.0f, y), 12.5f, 17.0f,
            m_app->getForegroundColor()) - 14.0f;
        y = drawWrapped("HIGHER: " + std::string(p.higher),
            Bounds(d.left(), d.right(), y - 400.0f, y), 12.5f, 17.0f,
            m_app->getHightlight1Color()) - 14.0f;
        y = drawWrapped("LOWER: " + std::string(p.lower),
            Bounds(d.left(), d.right(), y - 400.0f, y), 12.5f, 17.0f,
            m_app->getForegroundColor()) - 14.0f;

        if (p.upgrade >= 0 && !m_app->isUpgradeOwned(p.upgrade)) {
            drawWrapped("LOCKED - BUY THE " + m_app->getUpgradeInfo(p.upgrade).name
                + " UPGRADE IN THE CAREER GARAGE TO USE THIS VALUE.",
                Bounds(d.left(), d.right(), y - 200.0f, y), 12.5f, 17.0f,
                m_app->getRed());
        }
    }

    // --- Status line ---------------------------------------------------------
    {
        const Bounds statusBar = inner.verticalSplit(0.06f, 0.115f);
        if (!m_status.empty()) {
            if (m_statusError) {
                m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(m_app->getRed()));
            }
            drawCenteredText(m_status, statusBar, statusBar.height() * 0.5f, Bounds::center);
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getForegroundColor()));
        }
        else {
            drawCenteredText("CLICK - / + TO CHANGE A VALUE - THE RIGHT PANEL EXPLAINS EVERY VALUE",
                statusBar, statusBar.height() * 0.5f, Bounds::center);
        }
    }

    UiElement::render();
}

void BuilderPanel::onMouseClick(const Point &mouseLocal) {
    layout();

    if (m_backButton.overlaps(mouseLocal)) { m_app->closeBuilder(); return; }
    if (m_applyButton.overlaps(mouseLocal)) {
        buildScript();
        m_app->requestBuilderApply(m_scriptText);
        setStatus("APPLYING...", false);
        return;
    }
    if (m_resetButton.overlaps(mouseLocal)) {
        m_app->requestBuilderReset();
        setStatus("RESETTING...", false);
        return;
    }

    const int vis = visibleRows();
    for (int i = 0; i < vis; ++i) {
        const int index = m_scrollRow + i;
        if (index >= kParamCount) break;
        const float yTop = m_listBounds.top() - 4.0f - i * m_rowHeight;
        const float yBottom = yTop - m_rowHeight;
        const Bounds row(m_listBounds.left() + 4.0f, m_listBounds.right() - 4.0f,
            yBottom + 2.0f, yTop - 2.0f);
        if (!row.overlaps(mouseLocal)) continue;

        const Bounds minusBox = row.horizontalSplit(0.57f, 0.65f).inset(8.0f);
        const Bounds plusBox = row.horizontalSplit(0.91f, 0.99f).inset(8.0f);
        m_selected = index;
        if (minusBox.overlaps(mouseLocal)) adjust(index, -1.0f);
        else if (plusBox.overlaps(mouseLocal)) adjust(index, 1.0f);
        return;
    }
}

void BuilderPanel::onMouseScroll(int mouseScroll) {
    const int notches = mouseScroll / 120;
    if (notches == 0) return;
    m_scrollRow -= notches;
    const int vis = visibleRows();
    if (m_scrollRow > kParamCount - vis) m_scrollRow = kParamCount - vis;
    if (m_scrollRow < 0) m_scrollRow = 0;
}
