#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#endif /* _WIN32 */

#include <cstring>
#include "../dependencies/submodules/delta-studio/dependencies/libraries/stb/stb/stb_truetype.h"

#include "../include/engine_sim_application.h"

#include "../include/piston_object.h"
#include "../include/connecting_rod_object.h"
#include "../include/turbocharger_object.h"
#include "../include/constants.h"
#include "../include/units.h"
#include "../include/crankshaft_object.h"
#include "../include/cylinder_bank_object.h"
#include "../include/cylinder_head_object.h"
#include "../include/ui_button.h"
#include "../include/combustion_chamber_object.h"
#include "../include/csv_io.h"
#include "../include/exhaust_system.h"
#include "../include/feedback_comb_filter.h"
#include "../include/piston_engine_simulator.h"
#include "../include/utilities.h"

#include "../scripting/include/compiler.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <stdlib.h>
#include <sstream>

#if ATG_ENGINE_SIM_DISCORD_ENABLED
#include "../discord/Discord.h"
#endif

// Version of this fork (ES2D Turbo Version). The engine core is based on
// v2.1.0: the script editor's font. It is the Silkscreen face, loaded here
// through stb_truetype with a zeroed atlas (64 px glyphs into a 4096 x 4096
// alpha atlas - the same steps as DeltaEngine::LoadFont). The editor lays
// its text out with the real per-glyph advances (EditorPanel::columnX),
// which is what gives the code its compact look. The rest of the game keeps
// the console font untouched.
static dbasic::Font *LoadEditorFont(
    dbasic::DeltaEngine &engine, const std::string &path,
    int size = 4096, int fontSize = 64)
{
    FILE *f = nullptr;
    fopen_s(&f, path.c_str(), "rb");
    if (f == nullptr) return nullptr;

    unsigned char *ttf = new unsigned char[1 << 20];
    const size_t got = fread(ttf, 1, 1 << 20, f);
    fclose(f);
    if (got == 0) {
        delete[] ttf;
        return nullptr;
    }

    unsigned char *bitmap = new unsigned char[(size_t)size * size];
    memset(bitmap, 0, (size_t)size * size);
    stbtt_packedchar *cdata = new stbtt_packedchar[96];

    stbtt_pack_context ctx;
    stbtt_PackBegin(&ctx, bitmap, size, size, 0, 16, nullptr);
    stbtt_PackFontRange(&ctx, ttf, 0, (float)fontSize, 32, 96, cdata);
    stbtt_PackEnd(&ctx);
    delete[] ttf;

    dbasic::Font *font = new dbasic::Font;
    ysTexture *texture = nullptr;
    engine.GetDevice()->CreateAlphaTexture(&texture, size, size, bitmap);
    font->Initialize(32, 96, cdata, (float)fontSize, texture);
    delete[] cdata;
    return font;
}

// Engine Simulator 0.1.12a by AngeTheGreat. Bump this for every release -
// it shows up in the window title, the BUILD line and Discord, and
// tools/make-release.ps1 uses it for the release zip name.
std::string EngineSimApplication::s_buildVersion = "2.2.2";

// -----------------------------------------------------------------------------
// Built-in themes (mirror assets/themes/*.mr) - cycled in the app with [F4]
// -----------------------------------------------------------------------------

namespace {

struct ThemePreset {
    const char *name;
    int background, foreground, shadow, highlight1, highlight2;
    int pink, red, orange, yellow, blue, green;
};

const ThemePreset ThemePresets[] = {
    { "Default",      0x0E1012, 0xFFFFFF, 0x0E1012, 0xEF4545, 0xFFFFFF,
      0xF394BE, 0xEE4445, 0xF4802A, 0xFDBD2E, 0x77CEE0, 0xBDD869 },
    { "Amateur",      0x000000, 0xFFFFFF, 0x000000, 0xFF0000, 0xFFFFFF,
      0xFF00FF, 0xFF0000, 0xFF8000, 0xFFFF00, 0x0000FF, 0x00FF00 },
    { "Bubble Gum",   0xF394BE, 0xFFFFFF, 0xF394BE, 0xFDEAF2, 0xFFFFFF,
      0xFAD4E5, 0xF5A9CB, 0xFFD086, 0xFFD0C3, 0xCFD2DC, 0xD7F7D2 },
    { "Minimalistic", 0x000000, 0xFFFFFF, 0x000000, 0xFFFFFF, 0xFFFFFF,
      0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF },
    { "Night Vision", 0x000000, 0x4DFF68, 0x000000, 0x4DFF68, 0x4DFF68,
      0x4DFF68, 0x4DFF68, 0x4DFF68, 0x4DFF68, 0x4DFF68, 0x4DFF68 },
    { "Paper",        0xF8F2F0, 0x63AAFF, 0xF8F2F0, 0x63AAFF, 0x63AAFF,
      0x63AAFF, 0x63AAFF, 0x63AAFF, 0x63AAFF, 0x63AAFF, 0x63AAFF },
};

const int ThemeCount = (int)(sizeof(ThemePresets) / sizeof(ThemePresets[0]));

// -----------------------------------------------------------------------------
// Layouts - cycled in the app with [F5]. Each layout places some (or all) of
// the clusters; anything not listed is hidden. Coordinates are fractions of
// the window: x0, y0, x1, y1 with y measured from the bottom.
// -----------------------------------------------------------------------------

enum LayoutElement {
    LayoutEngine = 0,
    LayoutRight,
    LayoutOsc,
    LayoutPerf,
    LayoutLoadSim,
    LayoutMixer,
    LayoutInfo
};

struct LayoutRect {
    int element;
    float x0, y0, x1, y1;
};

struct LayoutPreset {
    const char *name;
    const LayoutRect *rects;
    int count;
};

#define LAYOUT_RECTS(arrayName) \
    (int)(sizeof(arrayName) / sizeof(LayoutRect))

const LayoutRect LayoutDefault[] = {
    { LayoutInfo,    0.0f,        7.0f / 9.0f, 1.0f / 3.0f, 1.0f },
    { LayoutMixer,   0.0f,        2.0f / 3.0f, 1.0f / 3.0f, 7.0f / 9.0f },
    { LayoutPerf,    0.0f,        1.0f / 3.0f, 1.0f / 3.0f, 2.0f / 3.0f },
    { LayoutLoadSim, 0.0f,        0.0f,        1.0f / 3.0f, 1.0f / 3.0f },
    { LayoutEngine,  1.0f / 3.0f, 0.5f,        2.0f / 3.0f, 1.0f },
    { LayoutOsc,     1.0f / 3.0f, 0.0f,        2.0f / 3.0f, 0.5f },
    { LayoutRight,   2.0f / 3.0f, 0.0f,        1.0f,        1.0f },
};

const LayoutRect LayoutEngineWall[] = {
    { LayoutEngine, 0.0f, 0.24f, 0.62f, 1.0f },
    { LayoutInfo,   0.0f, 0.0f,  0.62f, 0.24f },
    { LayoutRight,  0.62f, 0.0f, 1.0f,  1.0f },
};

const LayoutRect LayoutDynoSheet[] = {
    { LayoutOsc,   0.0f, 0.26f, 0.62f, 1.0f },
    { LayoutInfo,  0.0f, 0.0f,  0.62f, 0.26f },
    { LayoutRight, 0.62f, 0.0f, 1.0f,  1.0f },
};

const LayoutRect LayoutHalf[] = {
    { LayoutEngine, 0.0f, 0.20f, 0.5f, 1.0f },
    { LayoutInfo,   0.0f, 0.0f,  0.5f, 0.20f },
    { LayoutRight,  0.5f, 0.0f,  1.0f, 1.0f },
};

const LayoutRect LayoutEngineTop[] = {
    { LayoutEngine, 0.0f, 0.35f, 1.0f, 1.0f },
    { LayoutRight,  0.0f, 0.0f,  0.5f, 0.35f },
    { LayoutInfo,   0.5f, 0.0f,  1.0f, 0.35f },
};

const LayoutRect LayoutRightColumn[] = {
    { LayoutEngine, 0.0f, 0.22f, 0.68f, 1.0f },
    { LayoutInfo,   0.0f, 0.0f,  0.68f, 0.22f },
    { LayoutRight,  0.68f, 0.5f, 1.0f,  1.0f },
    { LayoutOsc,    0.68f, 0.0f, 1.0f,  0.5f },
};

const LayoutRect LayoutWideEngine[] = {
    { LayoutEngine,  0.0f, 0.30f, 1.0f, 1.0f },
    { LayoutInfo,    0.0f, 0.0f,  0.36f, 0.30f },
    { LayoutMixer,   0.36f, 0.0f, 0.68f, 0.30f },
    { LayoutLoadSim, 0.68f, 0.0f, 1.0f,  0.30f },
};

const LayoutRect LayoutCenterStage[] = {
    { LayoutRight,   0.0f,  0.0f,  0.25f, 1.0f },
    { LayoutEngine,  0.25f, 0.30f, 0.75f, 1.0f },
    { LayoutInfo,    0.25f, 0.0f,  0.75f, 0.30f },
    { LayoutOsc,     0.75f, 0.55f, 1.0f,  1.0f },
    { LayoutLoadSim, 0.75f, 0.0f,  1.0f,  0.55f },
};

const LayoutRect LayoutLeftDash[] = {
    { LayoutRight,  0.0f,  0.35f, 0.32f, 1.0f },
    { LayoutOsc,    0.0f,  0.0f,  0.32f, 0.35f },
    { LayoutEngine, 0.32f, 0.24f, 1.0f,  1.0f },
    { LayoutInfo,   0.32f, 0.0f,  1.0f,  0.24f },
};

const LayoutRect LayoutBottomDash[] = {
    { LayoutEngine, 0.0f,  0.36f, 1.0f, 1.0f },
    { LayoutRight,  0.0f,  0.0f,  0.40f, 0.36f },
    { LayoutInfo,   0.40f, 0.0f,  1.0f,  0.36f },
};

const LayoutRect LayoutDynoEngine[] = {
    { LayoutOsc,    0.0f,  0.30f, 0.55f, 1.0f },
    { LayoutEngine, 0.55f, 0.30f, 1.0f,  1.0f },
    { LayoutInfo,   0.0f,  0.0f,  0.55f, 0.30f },
    { LayoutRight,  0.55f, 0.0f,  1.0f,  0.30f },
};

const LayoutRect LayoutTinyTach[] = {
    { LayoutEngine, 0.0f,  0.0f,  0.78f, 1.0f },
    { LayoutRight,  0.78f, 0.0f,  1.0f,  1.0f },
    { LayoutInfo,   0.0f,  0.80f, 0.30f, 1.0f },
};

const LayoutRect LayoutTuner[] = {
    { LayoutEngine,  0.0f,  0.40f, 0.40f, 1.0f },
    { LayoutRight,   0.40f, 0.40f, 0.70f, 1.0f },
    { LayoutOsc,     0.70f, 0.40f, 1.0f,  1.0f },
    { LayoutInfo,    0.0f,  0.20f, 1.0f,  0.40f },
    { LayoutMixer,   0.0f,  0.0f,  0.50f, 0.20f },
    { LayoutLoadSim, 0.50f, 0.0f,  1.0f,  0.20f },
};

const LayoutRect LayoutTachOnly[] = {
    { LayoutRight,  0.25f, 0.0f, 0.75f, 1.0f },
    { LayoutEngine, 0.0f,  0.0f, 0.25f, 1.0f },
    { LayoutInfo,   0.75f, 0.0f, 1.0f,  0.5f },
};

const LayoutPreset LayoutPresets[] = {
    { "Default",       LayoutDefault,     LAYOUT_RECTS(LayoutDefault) },
    { "Engine Wall",   LayoutEngineWall,  LAYOUT_RECTS(LayoutEngineWall) },
    { "Dyno Sheet",    LayoutDynoSheet,   LAYOUT_RECTS(LayoutDynoSheet) },
    { "Half & Half",   LayoutHalf,        LAYOUT_RECTS(LayoutHalf) },
    { "Engine Top",    LayoutEngineTop,   LAYOUT_RECTS(LayoutEngineTop) },
    { "Right Column",  LayoutRightColumn, LAYOUT_RECTS(LayoutRightColumn) },
    { "Wide Engine",   LayoutWideEngine,  LAYOUT_RECTS(LayoutWideEngine) },
    { "Center Stage",  LayoutCenterStage, LAYOUT_RECTS(LayoutCenterStage) },
    { "Left Dash",     LayoutLeftDash,    LAYOUT_RECTS(LayoutLeftDash) },
    { "Bottom Dash",   LayoutBottomDash,  LAYOUT_RECTS(LayoutBottomDash) },
    { "Dyno + Engine", LayoutDynoEngine,  LAYOUT_RECTS(LayoutDynoEngine) },
    { "Tiny Tach",     LayoutTinyTach,    LAYOUT_RECTS(LayoutTinyTach) },
    { "Tuner",         LayoutTuner,       LAYOUT_RECTS(LayoutTuner) },
    { "Tach Only",     LayoutTachOnly,    LAYOUT_RECTS(LayoutTachOnly) },
};

const int LayoutCount = (int)(sizeof(LayoutPresets) / sizeof(LayoutPresets[0]));

} // anonymous namespace

EngineSimApplication::EngineSimApplication() {
    m_assetPath = "";

    m_geometryVertexBuffer = nullptr;
    m_geometryIndexBuffer = nullptr;

    m_paused = false;
    m_recording = false;
    m_screenResolutionIndex = 0;
    for (int i = 0; i < ScreenResolutionHistoryLength; ++i) {
        m_screenResolution[i][0] = m_screenResolution[i][1] = 0;
    }

    m_background = ysColor::srgbiToLinear(0x0E1012);
    m_foreground = ysColor::srgbiToLinear(0xFFFFFF);
    m_shadow = ysColor::srgbiToLinear(0x0E1012);
    m_highlight1 = ysColor::srgbiToLinear(0xEF4545);
    m_highlight2 = ysColor::srgbiToLinear(0xFFFFFF);
    m_pink = ysColor::srgbiToLinear(0xF394BE);
    m_red = ysColor::srgbiToLinear(0xEE4445);
    m_orange = ysColor::srgbiToLinear(0xF4802A);
    m_yellow = ysColor::srgbiToLinear(0xFDBD2E);
    m_blue = ysColor::srgbiToLinear(0x77CEE0);
    m_green = ysColor::srgbiToLinear(0xBDD869);

    m_displayHeight = (float)units::distance(2.0, units::foot);
    m_outputAudioBuffer = nullptr;
    m_audioSource = nullptr;

    m_torque = 0;
    m_dynoSpeed = 0;

    m_simulator = nullptr;
    m_engineView = nullptr;
    m_rightGaugeCluster = nullptr;
    m_temperatureGauge = nullptr;
    m_oscCluster = nullptr;
    m_performanceCluster = nullptr;
    m_loadSimulationCluster = nullptr;
    m_mixerCluster = nullptr;
    m_infoCluster = nullptr;
    m_loadEngineButton = nullptr;
    m_keybindsButton = nullptr;
    m_importThemeButton = nullptr;
    m_importLayoutButton = nullptr;
    m_styleButton = nullptr;
    m_demoButton = nullptr;
    m_stylePanel = nullptr;
    m_demoPanel = nullptr;
    m_keybindsPanel = nullptr;
    m_autoShift = false;
    m_exhaustCutout = false;
    m_convolutionUser = 1.0;

    m_settingsEnginePath = "";
    m_savedVolume = -1.0;
    m_savedConvolution = -1.0;
    m_savedHfGain = -1.0;
    m_savedLfNoise = -1.0;
    m_savedHfNoise = -1.0;
    m_savedSimFrequency = -1.0;
    m_savedAutoShift = -1;
    m_savedExhaustCutout = -1;
    m_settingsDirty = false;

    m_engineDialogRequested = false;
    m_themeDialogRequested = false;
    m_layoutDialogRequested = false;
    m_currentScriptPath = "../assets/main.mr";
    m_iceEngine = nullptr;
    m_mainRenderTarget = nullptr;

    m_vehicle = nullptr;
    m_transmission = nullptr;

    m_oscillatorSampleOffset = 0;
    m_gameWindowHeight = 256;
    m_screenWidth = 256;
    m_screenHeight = 256;
    m_screen = 0;
    m_viewParameters.Layer0 = 0;
    m_viewParameters.Layer1 = 0;

    m_displayAngle = 0.0f;
}

EngineSimApplication::~EngineSimApplication() {
    /* void */
}

void EngineSimApplication::initialize(void *instance, ysContextObject::DeviceAPI api) {
    dbasic::Path modulePath = dbasic::GetModulePath();
    dbasic::Path confPath = modulePath.Append("delta.conf");

    // settings.cfg lives next to the executable, so it is found no matter
    // what the process working directory happens to be (the file dialogs
    // used by LOAD ENGINE / IMPORT THEME / IMPORT LAYOUT can change it).
    m_settingsPath = modulePath.Append("settings.cfg").ToString();

    std::string enginePath = "../dependencies/submodules/delta-studio/engines/basic";
    m_assetPath = "../assets";
    if (confPath.Exists()) {
        std::fstream confFile(confPath.ToString(), std::ios::in);

        std::getline(confFile, enginePath);
        std::getline(confFile, m_assetPath);
        enginePath = modulePath.Append(enginePath).ToString();
        m_assetPath = modulePath.Append(m_assetPath).ToString();

        confFile.close();
    }

    m_engine.GetConsole()->SetDefaultFontDirectory(enginePath + "/fonts/");

    const std::string shaderPath = enginePath + "/shaders/";
    const std::string winTitle = "Engine Sim | AngeTheGreat | v" + s_buildVersion;
    dbasic::DeltaEngine::GameEngineSettings settings;
    settings.API = api;
    settings.DepthBuffer = false;
    settings.Instance = instance;
    settings.ShaderDirectory = shaderPath.c_str();
    settings.WindowTitle = winTitle.c_str();
    settings.WindowPositionX = 0;
    settings.WindowPositionY = 0;
    settings.WindowStyle = ysWindow::WindowStyle::Windowed;
    settings.WindowWidth = 1920;
    settings.WindowHeight = 1080;

    m_engine.CreateGameWindow(settings);

    m_engine.GetDevice()->CreateSubRenderTarget(
        &m_mainRenderTarget,
        m_engine.GetScreenRenderTarget(),
        0,
        0,
        0,
        0);

    m_engine.InitializeShaderSet(&m_shaderSet);
    m_shaders.Initialize(
        &m_shaderSet,
        m_mainRenderTarget,
        m_engine.GetScreenRenderTarget(),
        m_engine.GetDefaultShaderProgram(),
        m_engine.GetDefaultInputLayout());
    // v1.7.0: textured UI images (STYLE screen layout thumbnails). Has to be
    // created before the console text stage so images sit above the UI
    // shapes and below the text.
    m_imageRenderer.initialize(
        this,
        &m_shaderSet,
        m_engine.GetScreenRenderTarget(),
        m_assetPath + "/shaders/image_shader.fx");
    m_engine.InitializeConsoleShaders(&m_shaderSet);
    m_engine.SetShaderSet(&m_shaderSet);

    // v2.1.0: the script editor font (see LoadEditorFont above). The editor
    // screen draws entirely in it; every other screen keeps the console font.
    m_scriptFont = LoadEditorFont(m_engine, enginePath + "/fonts/Silkscreen/slkscr.ttf");

    m_shaders.SetClearColor(ysColor::srgbiToLinear(0x34, 0x98, 0xdb));

    m_assetManager.SetEngine(&m_engine);

    m_engine.GetDevice()->CreateIndexBuffer(
        &m_geometryIndexBuffer, sizeof(unsigned short) * 200000, nullptr);
    m_engine.GetDevice()->CreateVertexBuffer(
        &m_geometryVertexBuffer, sizeof(dbasic::Vertex) * 100000, nullptr);

    m_geometryGenerator.initialize(100000, 200000);

    initialize();
}

void EngineSimApplication::initialize() {
    m_shaders.SetClearColor(ysColor::srgbiToLinear(0x34, 0x98, 0xdb));
    m_assetManager.CompileInterchangeFile((m_assetPath + "/assets").c_str(), 1.0f, true);
    m_assetManager.LoadSceneFile((m_assetPath + "/assets").c_str(), true);

    m_textRenderer.SetEngine(&m_engine);
    m_textRenderer.SetRenderer(m_engine.GetUiRenderer());
    m_textRenderer.SetFont(m_engine.GetConsole()->GetFont());

    // Restore the settings saved by the previous session (settings.cfg).
    loadSettings();

    // v1.8.0: apply the saved live-tuning values (turbo pitch, boost trim,
    // test driver tuning). The defaults above stay if nothing was saved.
    if (m_savedTurboPitch > 0.0) m_turboPitch = clamp(m_savedTurboPitch, 0.50, 2.00);
    if (m_savedBoostTrim > 0.0) m_boostTrim = clamp(m_savedBoostTrim, 0.10, 1.20);
    if (m_savedDriverLaunchRpm >= 0.0) m_driverLaunchRpm = m_savedDriverLaunchRpm;
    if (m_savedDriverShiftRpm >= 0.0) m_driverShiftRpm = m_savedDriverShiftRpm;
    if (m_savedDriverDistance >= 0) m_driverDistance = std::min(2, m_savedDriverDistance);
    if (m_savedDriverRollingKmh >= 0.0) m_driverRollingKmh = m_savedDriverRollingKmh;

    // v2.0.0: the game starts on the main menu (CREATIVE / CAREER).
    m_screen = ScreenMainMenu;

    // Restore the layout by name: a built-in preset or a custom
    // assets/layouts/*.layout file (found by scanning the folder, which is
    // just cheap text parsing).
    scanLayouts();
    m_layoutIndex = 0;
    if (!m_savedLayoutName.empty()) {
        bool found = false;
        for (int i = 0; i < LayoutCount && !found; ++i) {
            if (m_savedLayoutName == LayoutPresets[i].name) {
                m_layoutIndex = i;
                found = true;
            }
        }
        for (int i = 0; i < (int)m_customLayouts.size() && !found; ++i) {
            if (m_savedLayoutName == m_customLayouts[i].name) {
                m_layoutIndex = LayoutCount + i;
                found = true;
            }
        }
    }

    if (!m_settingsEnginePath.empty()) {
        // The engine loaded last time: try to load it again. If it no longer
        // exists (or no longer compiles): report it and load no engine.
        if (!loadEngineScriptFile(m_settingsEnginePath)) {
            loadEngine(nullptr, nullptr, nullptr);
            refreshUserInterface();
            m_infoCluster->setLogMessage(
                "SAVED ENGINE NOT FOUND: " + m_settingsEnginePath);
        }
    }
    else if (!loadScript()) {
        // The startup script could not be compiled: enter the "no engine" state
        loadEngine(nullptr, nullptr, nullptr);
        refreshUserInterface();
    }

    // v1.7.0: personal bests of the loaded engine (drag strip ghost).
    loadPersonalBests();

    m_audioBuffer.initialize(44100, 44100);
    m_audioBuffer.m_writePointer = (int)(44100 * 0.1);

    ysAudioParameters params;
    params.m_bitsPerSample = 16;
    params.m_channelCount = 1;
    params.m_sampleRate = 44100;
    m_outputAudioBuffer =
        m_engine.GetAudioDevice()->CreateBuffer(&params, 44100);

    m_audioSource = m_engine.GetAudioDevice()->CreateSource(m_outputAudioBuffer);
    m_audioSource->SetMode((m_simulator->getEngine() != nullptr)
        ? ysAudioSource::Mode::Loop
        : ysAudioSource::Mode::Stop);
    m_audioSource->SetPan(0.0f);
    m_audioSource->SetVolume(1.0f);

#ifdef ATG_ENGINE_SIM_DISCORD_ENABLED
    // Create a global instance of discord-rpc
    CDiscord::CreateInstance();

    // Enable it, this needs to be set via a config file of some sort. 
    GetDiscordManager()->SetUseDiscord(true);

    updateDiscordStatus();
#endif /* ATG_ENGINE_SIM_DISCORD_ENABLED */
}

// Publishes the loaded engine's name to Discord rich presence. Called on
// startup and whenever a different engine is loaded.
void EngineSimApplication::updateDiscordStatus() {
#ifdef ATG_ENGINE_SIM_DISCORD_ENABLED
    if (GetDiscordManager() == nullptr) return;

    DiscordRichPresence passMe = { 0 };

    std::string engineName = (m_iceEngine != nullptr)
        ? m_iceEngine->getName()
        : "Broken Engine";

    GetDiscordManager()->SetStatus(passMe, engineName, s_buildVersion);
#endif /* ATG_ENGINE_SIM_DISCORD_ENABLED */
}

void EngineSimApplication::process(float frame_dt) {
    frame_dt = static_cast<float>(clamp(frame_dt, 1 / 200.0f, 1 / 30.0f));

#ifdef ATG_ENGINE_SIM_DISCORD_ENABLED
    if (GetDiscordManager() != nullptr) {
        GetDiscordManager()->UpdateDiscordConnection();
    }
#endif /* ATG_ENGINE_SIM_DISCORD_ENABLED */

    double speed = 1.0 / 1.0;
    // Slow-motion keys (1-5) are off in the script editor (digits type).
    if (m_screen != ScreenEditor) {
        if (m_engine.IsKeyDown(ysKey::Code::N1)) {
            speed = 1 / 10.0;
        }
        else if (m_engine.IsKeyDown(ysKey::Code::N2)) {
            speed = 1 / 100.0;
        }
        else if (m_engine.IsKeyDown(ysKey::Code::N3)) {
            speed = 1 / 200.0;
        }
        else if (m_engine.IsKeyDown(ysKey::Code::N4)) {
            speed = 1 / 500.0;
        }
        else if (m_engine.IsKeyDown(ysKey::Code::N5)) {
            speed = 1 / 1000.0;
        }
    }

    if (m_engine.IsKeyDown(ysKey::Code::F1)) {
        m_displayAngle += frame_dt * 1.0f;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::F2)) {
        m_displayAngle -= frame_dt * 1.0f;
    }
    else if (m_engine.ProcessKeyDown(ysKey::Code::F3)) {
        m_displayAngle = 0.0f;
    }

    m_simulator->setSimulationSpeed(speed);

    const double avgFramerate = clamp(m_engine.GetAverageFramerate(), 30.0f, 1000.0f);
    m_simulator->startFrame(1 / avgFramerate);

    auto proc_t0 = std::chrono::steady_clock::now();
    const int iterationCount = m_simulator->getFrameIterationCount();
    while (m_simulator->simulateStep()) {
        m_oscCluster->sample();
    }

    auto proc_t1 = std::chrono::steady_clock::now();

    m_simulator->endFrame();

    // Drag strip timer: 0-60 mph, 0-100 km/h, 1/4 mile.
    updateDragTimer(frame_dt);

    auto duration = proc_t1 - proc_t0;
    if (iterationCount > 0) {
        m_performanceCluster->addTimePerTimestepSample(
            (duration.count() / 1E9) / iterationCount);
    }

    const SampleOffset safeWritePosition = m_audioSource->GetCurrentWritePosition();
    const SampleOffset writePosition = m_audioBuffer.m_writePointer;

    SampleOffset targetWritePosition =
        m_audioBuffer.getBufferIndex(safeWritePosition, (int)(44100 * 0.1));
    SampleOffset maxWrite = m_audioBuffer.offsetDelta(writePosition, targetWritePosition);

    SampleOffset currentLead = m_audioBuffer.offsetDelta(safeWritePosition, writePosition);
    SampleOffset newLead = m_audioBuffer.offsetDelta(safeWritePosition, targetWritePosition);

    if (currentLead > 44100 * 0.5) {
        m_audioBuffer.m_writePointer = m_audioBuffer.getBufferIndex(safeWritePosition, (int)(44100 * 0.05));
        currentLead = m_audioBuffer.offsetDelta(safeWritePosition, m_audioBuffer.m_writePointer);
        maxWrite = m_audioBuffer.offsetDelta(m_audioBuffer.m_writePointer, targetWritePosition);
    }

    if (currentLead > newLead) {
        maxWrite = 0;
    }

    int16_t *samples = new int16_t[maxWrite];
    const int readSamples = m_simulator->readAudioOutput(maxWrite, samples);

    for (SampleOffset i = 0; i < (SampleOffset)readSamples && i < maxWrite; ++i) {
        const int16_t sample = samples[i];
        if (m_oscillatorSampleOffset % 4 == 0) {
            m_oscCluster->getAudioWaveformOscilloscope()->addDataPoint(
                m_oscillatorSampleOffset,
                sample / (float)(INT16_MAX));
        }

        m_audioBuffer.writeSample(sample, m_audioBuffer.m_writePointer, (int)i);

        m_oscillatorSampleOffset = (m_oscillatorSampleOffset + 1) % (44100 / 10);
    }

#ifdef ATG_ENGINE_SIM_VIDEO_CAPTURE
    // Video recording: the same samples go into the recording's audio track.
    if (isRecording()) {
        m_encoder.submitAudio(samples, readSamples);
    }
#endif /* ATG_ENGINE_SIM_VIDEO_CAPTURE */

    delete[] samples;

    if (readSamples > 0) {
        SampleOffset size0, size1;
        void *data0, *data1;
        m_audioSource->LockBufferSegment(
            m_audioBuffer.m_writePointer, readSamples, &data0, &size0, &data1, &size1);

        m_audioBuffer.copyBuffer(
            reinterpret_cast<int16_t *>(data0), m_audioBuffer.m_writePointer, size0);
        m_audioBuffer.copyBuffer(
            reinterpret_cast<int16_t *>(data1),
            m_audioBuffer.getBufferIndex(m_audioBuffer.m_writePointer, size0),
            size1);

        m_audioSource->UnlockBufferSegments(data0, size0, data1, size1);
        m_audioBuffer.commitBlock(readSamples);
    }

    m_performanceCluster->addInputBufferUsageSample(
        (double)m_simulator->getSynthesizerInputLatency() / m_simulator->getSynthesizerInputLatencyTarget());
    m_performanceCluster->addAudioLatencySample(
        m_audioBuffer.offsetDelta(m_audioSource->GetCurrentWritePosition(), m_audioBuffer.m_writePointer) / (44100 * 0.1));
}

void EngineSimApplication::render() {
    // v1.7.0: UI images (layout thumbnails) queued by the panels this frame.
    m_imageRenderer.reset();

    for (SimulationObject *object : m_objects) {
        object->generateGeometry();
    }

    m_viewParameters.Sublayer = 0;
    for (SimulationObject *object : m_objects) {
        object->render(&getViewParameters());
    }

    m_viewParameters.Sublayer = 1;
    for (SimulationObject *object : m_objects) {
        object->render(&getViewParameters());
    }

    m_viewParameters.Sublayer = 2;
    for (SimulationObject *object : m_objects) {
        object->render(&getViewParameters());
    }

    m_uiManager.render();
    m_imageRenderer.flush();
}

float EngineSimApplication::pixelsToUnits(float pixels) const {
    const float f = m_displayHeight / m_engineView->m_bounds.height();
    return pixels * f;
}

float EngineSimApplication::unitsToPixels(float units) const {
    const float f = m_engineView->m_bounds.height() / m_displayHeight;
    return units * f;
}

void EngineSimApplication::run() {
    while (true) {
        m_engine.StartFrame();

        if (!m_engine.IsOpen()) break;
        if (m_engine.ProcessKeyDown(ysKey::Code::Escape)) {
            // In the script editor [Esc] goes back to the main menu - unless
            // the Ctrl+F find bar is open: then the editor gets the key and
            // closes the find bar instead (see EditorPanel::processInput).
            if (m_screen == ScreenEditor) {
                if (m_editorPanel == nullptr || !m_editorPanel->isFindActive()) {
                    m_screen = ScreenMainMenu;
                }
            }
            else break;
        }

        if (m_screen != ScreenEditor && m_engine.ProcessKeyDown(ysKey::Code::Return)) {
            m_audioSource->SetMode(ysAudioSource::Mode::Stop);
            if (loadScript()) {
                m_infoCluster->setLogMessage("LOADED ENGINE: " + m_iceEngine->getName());
            }
            else {
                m_infoCluster->setLogMessage("FAILED TO LOAD ENGINE (SEE error_log.log)");
            }

            if (m_simulator->getEngine() != nullptr) {
                m_audioSource->SetMode(ysAudioSource::Mode::Loop);
            }
        }

        // Handle pending "Load Engine" dialog requests here, before the
        // simulator and UI are updated for this frame. This guarantees that
        // the freshly created UI receives an update pass before it is first
        // rendered (clusters propagate engine/simulator pointers to their
        // child elements in update()).
        if (m_engineDialogRequested) {
            m_engineDialogRequested = false;
            openEngineLoadDialog();
        }

        if (m_themeDialogRequested) {
            m_themeDialogRequested = false;
            openThemeImportDialog();
        }

        if (m_layoutDialogRequested) {
            m_layoutDialogRequested = false;
            openLayoutImportDialog();
        }

        // v1.7.0: deferred STYLE / DEMOS panel actions (a theme switch
        // rebuilds the UI, including the panel handling the click).
        if (m_requestedTheme >= 0) {
            const int index = m_requestedTheme;
            m_requestedTheme = -1;
            selectThemeByIndex(index);
        }

        if (m_requestedLayout >= 0) {
            const int index = m_requestedLayout;
            m_requestedLayout = -1;
            selectLayoutByIndex(index);
        }

        if (m_requestedDemo >= 0) {
            const int index = m_requestedDemo;
            m_requestedDemo = -1;
            loadDemoByIndex(index);
        }

        // v2.0.0: deferred main-menu / career / editor actions (a script load
        // rebuilds the UI, including the panel that made the request).
        if (m_requestedMode >= 0) {
            const int mode = m_requestedMode;
            m_requestedMode = -1;
            if (mode == 0) enterCreativeMode();
            else if (mode == 2) enterScriptEditor();
            else enterCareerMode();
        }

        // ENGINE BUILDER (career): the script load rebuilds the UI, so the
        // builder is reopened from the save after the load.
        if (m_requestedBuilderApply) {
            m_requestedBuilderApply = false;
            std::string message;
            const bool ok = careerApplyScript(m_requestedBuilderText, &message);
            openBuilder();
            if (m_builderPanel != nullptr) m_builderPanel->setResult(message, !ok);
        }
        if (m_requestedBuilderReset) {
            m_requestedBuilderReset = false;
            resetCareerTune();
            careerResetScript();
            openBuilder();
            if (m_builderPanel != nullptr) {
                m_builderPanel->setResult("ENGINE RESET TO STOCK", false);
            }
        }

        // v2.2.0: switch cars from the garage (the script load rebuilds the UI).
        if (m_requestedCareerCar >= 0) {
            const int car = m_requestedCareerCar;
            m_requestedCareerCar = -1;
            selectCareerCar(car);
            m_screen = ScreenCareer;
            if (m_infoCluster != nullptr) {
                m_infoCluster->setLogMessage("CAR: " + getCareerCarName());
            }
        }

        // SCRIPT EDITOR (sandbox, from the main menu): free edit, no validation.
        if (m_requestedEditorApply) {
            m_requestedEditorApply = false;
            std::string message;
            const bool ok = editorApplyScript(m_requestedEditorText, &message);
            if (m_editorPanel != nullptr) {
                m_editorPanel->openText(m_requestedEditorText);
                m_editorPanel->setResult(message, !ok);
            }
            m_screen = ScreenEditor;
        }
        if (m_requestedEditorReset) {
            m_requestedEditorReset = false;
            editorResetScript();
            openEditor();
            if (m_editorPanel != nullptr) {
                m_editorPanel->setResult("SCRIPT RESET TO STOCK", false);
            }
        }

        if (m_engine.ProcessKeyDown(ysKey::Code::Tab)
            && m_screen != ScreenEditor && m_screen != ScreenMainMenu)
        {
            // v2.2.0: [Tab] only toggles the dash (0) and the engine view (1).
            // Every other page is opened from a dash button: AUDIO, ENGINE
            // SPEC, KEYBINDS, STYLE, DEMOS and CAREER HUB (career only).
            // [Tab] types spaces in the editor.
            static const int kTabScreens[] = { 0, 1 };
            const int *screens = kTabScreens;
            const int count = 2;

            int index = 0;
            for (int i = 0; i < count; ++i) {
                if (screens[i] == m_screen) { index = i; break; }
            }
            m_screen = screens[(index + 1) % count];

            if (m_screen == 4 && m_stylePanel != nullptr) refreshStyleLists();
            if (m_screen == 5 && m_demoPanel != nullptr) scanDemos();
        }

        if (m_screen != ScreenEditor && m_engine.ProcessKeyDown(ysKey::Code::F)) {
            if (m_engine.GetGameWindow()->GetWindowStyle() != ysWindow::WindowStyle::Fullscreen) {
                m_engine.GetGameWindow()->SetWindowStyle(ysWindow::WindowStyle::Fullscreen);
                m_infoCluster->setLogMessage("Entered fullscreen mode");
            }
            else {
                m_engine.GetGameWindow()->SetWindowStyle(ysWindow::WindowStyle::Windowed);
                m_infoCluster->setLogMessage("Exited fullscreen mode");
            }
        }

        m_gameWindowHeight = m_engine.GetGameWindow()->GetGameHeight();
        m_screenHeight = m_engine.GetGameWindow()->GetScreenHeight();
        m_screenWidth = m_engine.GetGameWindow()->GetScreenWidth();

        updateScreenSizeStability();

        if (m_screen == ScreenEditor && m_editorPanel != nullptr) {
            // The script editor owns the keyboard while it is open.
            m_editorPanel->processInput(m_engine.GetFrameLength());
        }
        else if (m_screen <= 7) {
            processEngineInput();
        }

        // Persist changed settings (volume, audio trims, toggles, engine).
        if (m_settingsDirty) {
            m_settingsDirty = false;
            saveSettings();
        }

        if (m_screen != ScreenEditor && m_engine.ProcessKeyDown(ysKey::Code::Insert) &&
            m_engine.GetGameWindow()->IsActive()) {
            if (!isRecording() && readyToRecord()) {
                startRecording();
            }
            else if (isRecording()) {
                stopRecording();
            }
            else if (!isRecording() && m_infoCluster != nullptr) {
                // H.264 needs an even, stable frame size: an odd-width
                // window (or one that is still being resized) can't record.
                m_infoCluster->setLogMessage(
                    "CANNOT RECORD: WINDOW WIDTH MUST BE EVEN & SIZE STABLE (OR USE FULLSCREEN)");
            }
        }

        if (isRecording() && !readyToRecord()) {
            stopRecording();
        }

#ifdef ATG_ENGINE_SIM_VIDEO_CAPTURE
        if (isRecording()
            && m_encoder.getError() != atg_dtv::Encoder::Error::None)
        {
            // The encoder failed (e.g. could not open the output file):
            // stop and let stopRecording() log the error code.
            stopRecording();
        }
#endif

        if (!m_paused || m_engine.ProcessKeyDown(ysKey::Code::Right)) {
            process(m_engine.GetFrameLength());
        }

        m_uiManager.update(m_engine.GetFrameLength());

        renderScene();

        m_engine.EndFrame();

        if (isRecording()) {
            recordFrame();
        }
    }

    if (isRecording()) {
        stopRecording();
    }

    // Save the settings one last time on exit.
    saveSettings();

    m_simulator->endAudioRenderingThread();
}

void EngineSimApplication::destroy() {
    m_shaderSet.Destroy();

    m_engine.GetDevice()->DestroyGPUBuffer(m_geometryVertexBuffer);
    m_engine.GetDevice()->DestroyGPUBuffer(m_geometryIndexBuffer);

    m_assetManager.Destroy();
    m_engine.Destroy();

    m_simulator->destroy();
    m_audioBuffer.destroy();
}

void EngineSimApplication::loadEngine(
    Engine *engine,
    Vehicle *vehicle,
    Transmission *transmission)
{
    destroyObjects();

    m_dynoRun = DynoRun();
    m_dynoGhostSamples.clear();

    // Street pack state is per engine load.
    m_nitrousArmed = false;
    m_nitrousWasFiring = false;
    m_nitrousEmptyWarned = false;
    m_dragRunActive = false;
    m_dragQuarterDone = false;
    m_dragHalfDone = false;
    m_dragMileDone = false;
    m_dragRunRolling = false;
    m_dragRunTime = 0.0;
    m_dragTime60 = -1.0;
    m_dragTime100 = -1.0;
    m_dragTime300 = -1.0;
    m_dragTimeQuarter = -1.0;
    m_dragTimeHalf = -1.0;
    m_dragTimeMile = -1.0;
    m_dragTrapSpeed = 0.0;
    m_dragTrapHalf = 0.0;
    m_dragTrapMile = 0.0;
    m_testDriver = false;
    m_testDriverState = 0;
    m_testDriverTimer = 0.0;
    m_driverThrottle = 0.0;
    m_driverClutch = 1.0;
    m_driverStarter = false;
    m_driverBrake = 0.0;

    // Carry the user's audio settings across engine loads: the live values
    // from the running simulator if there is one (loading another engine, or
    // leaving the "no engine" state), otherwise the values settings.cfg gave
    // us at startup (or -1 = "use the script defaults").
    double carryVolume = m_savedVolume;
    double carryConvolution = m_savedConvolution;
    double carryHfGain = m_savedHfGain;
    double carryLfNoise = m_savedLfNoise;
    double carryHfNoise = m_savedHfNoise;
    double carrySimFrequency = m_savedSimFrequency;
    int carryAutoShift = m_savedAutoShift;
    int carryExhaustCutout = m_savedExhaustCutout;
    double carryTractionControl = m_savedTractionControl;
    if (m_simulator != nullptr) {
        Synthesizer::AudioParameters current =
            m_simulator->synthesizer().getAudioParameters();
        carryVolume = current.volume;
        carryHfGain = current.dF_F_mix;
        carryLfNoise = current.airNoise;
        carryHfNoise = current.inputSampleNoise;
        carryConvolution = m_convolutionUser;
        carrySimFrequency = m_simulator->getSimulationFrequency();
        carryAutoShift = m_autoShift ? 1 : 0;
        carryExhaustCutout = m_exhaustCutout ? 1 : 0;
        if (m_vehicle != nullptr) {
            carryTractionControl = m_vehicle->getTractionControl();
        }
    }

    if (m_simulator != nullptr) {
        m_simulator->releaseSimulation();
        delete m_simulator;
    }

    if (m_vehicle != nullptr) {
        delete m_vehicle;
        m_vehicle = nullptr;
    }

    if (m_transmission != nullptr) {
        delete m_transmission;
        m_transmission = nullptr;
    }

    if (m_iceEngine != nullptr) {
        m_iceEngine->destroy();
        delete m_iceEngine;
    }

    m_iceEngine = engine;
    m_vehicle = vehicle;
    m_transmission = transmission;

    if (engine == nullptr || vehicle == nullptr || transmission == nullptr) {
        // "No engine" state (e.g. the saved engine script no longer exists):
        // keep an empty simulator that steps nothing, so the app stays alive
        // and a new engine can still be loaded.
        PistonEngineSimulator *emptySimulator = new PistonEngineSimulator;
        Simulator::Parameters simulatorParams;
        simulatorParams.systemType = Simulator::SystemType::NsvOptimized;
        emptySimulator->initialize(simulatorParams);
        emptySimulator->loadSimulation(nullptr, nullptr, nullptr);
        m_simulator = emptySimulator;

        // Keep the saved audio trims on the empty simulator too (the mixer
        // gauges show them, and they carry over if an engine is loaded next).
        {
            Synthesizer::AudioParameters emptyParams =
                emptySimulator->synthesizer().getAudioParameters();
            if (carryVolume >= 0.0) {
                emptyParams.volume = static_cast<float>(carryVolume);
            }
            if (carryHfGain >= 0.0) {
                emptyParams.dF_F_mix = static_cast<float>(carryHfGain);
            }
            if (carryLfNoise >= 0.0) {
                emptyParams.airNoise = static_cast<float>(carryLfNoise);
            }
            if (carryHfNoise >= 0.0) {
                emptyParams.inputSampleNoise = static_cast<float>(carryHfNoise);
            }
            emptySimulator->synthesizer().setAudioParameters(emptyParams);
            if (carrySimFrequency > 0.0) {
                emptySimulator->setSimulationFrequency(carrySimFrequency);
            }
        }

        m_iceEngine = nullptr;
        m_viewParameters.Layer1 = 0;

        updateDiscordStatus();

        return;
    }

    m_simulator = engine->createSimulator(vehicle, transmission);

    createObjects(engine);

    m_viewParameters.Layer1 = engine->getMaxDepth();
    engine->calculateDisplacement();

    m_simulator->setSimulationFrequency(engine->getSimulationFrequency());

    Synthesizer::AudioParameters audioParams = m_simulator->synthesizer().getAudioParameters();
    audioParams.inputSampleNoise = static_cast<float>(engine->getInitialJitter());
    audioParams.airNoise = static_cast<float>(engine->getInitialNoise());
    audioParams.dF_F_mix = static_cast<float>(engine->getInitialHighFrequencyGain());
    m_simulator->synthesizer().setAudioParameters(audioParams);

    // Per-engine app state: convolution amount (the script's `convolution`,
    // scaled down while the exhaust cutout is open), auto-shift starting
    // state (transmission's `auto_shift`), cutout closed.
    m_convolutionUser = engine->getConvolution();
    m_autoShift = transmission->isAutoShift();
    m_exhaustCutout = false;
    engine->setExhaustCutout(false);
    m_intercoolerSpray = false;
    engine->setIntercoolerSpray(false);
    engine->setConsequencesEnabled(m_consequences);
    m_wasOverboost = false;
    m_wasKnocking = false;
    applyConvolution();

    // v1.8.0: the live tuning is app-level, so it carries across engine loads.
    applyTurboPitch();
    applyBoostTrim();

    // Carried / saved settings override the script / app defaults: the audio
    // trims, simulation frequency and the auto-shift / exhaust cutout toggles.
    {
        Synthesizer::AudioParameters carriedParams =
            m_simulator->synthesizer().getAudioParameters();
        if (carryVolume >= 0.0) {
            carriedParams.volume = static_cast<float>(carryVolume);
        }
        if (carryHfGain >= 0.0) {
            carriedParams.dF_F_mix = static_cast<float>(carryHfGain);
        }
        if (carryLfNoise >= 0.0) {
            carriedParams.airNoise = static_cast<float>(carryLfNoise);
        }
        if (carryHfNoise >= 0.0) {
            carriedParams.inputSampleNoise = static_cast<float>(carryHfNoise);
        }
        m_simulator->synthesizer().setAudioParameters(carriedParams);

        if (carryConvolution >= 0.0) {
            m_convolutionUser = carryConvolution;
        }
        if (carrySimFrequency > 0.0) {
            m_simulator->setSimulationFrequency(carrySimFrequency);
        }
        if (carryAutoShift >= 0) {
            m_autoShift = (carryAutoShift != 0);
        }
        if (carryExhaustCutout >= 0) {
            m_exhaustCutout = (carryExhaustCutout != 0);
            engine->setExhaustCutout(m_exhaustCutout);
        }
        if (carryTractionControl >= 0.0) {
            vehicle->setTractionControl(carryTractionControl);
        }
        applyConvolution();
    }

    for (int i = 0; i < engine->getExhaustSystemCount(); ++i) {
        ImpulseResponse *response = engine->getExhaustSystem(i)->getImpulseResponse();

        ysWindowsAudioWaveFile waveFile;
        waveFile.OpenFile(response->getFilename().c_str());
        waveFile.InitializeInternalBuffer(waveFile.GetSampleCount());
        waveFile.FillBuffer(0);
        waveFile.CloseFile();

        m_simulator->synthesizer().initializeImpulseResponse(
            reinterpret_cast<const int16_t *>(waveFile.GetBuffer()),
            waveFile.GetSampleCount(),
            response->getVolume(),
            i
        );

        waveFile.DestroyInternalBuffer();
    }

    m_simulator->startAudioRenderingThread();

    // A new engine is running: update the Discord rich presence.
    updateDiscordStatus();
}

void EngineSimApplication::applyConvolution() {
    if (m_simulator == nullptr) return;

    // The exhaust cutout bypasses the muffler: while it is open the exhaust
    // is more direct (less reverb), on top of being louder and freer flowing.
    const double cutoutScale = m_exhaustCutout ? 0.45 : 1.0;

    Synthesizer::AudioParameters audioParams =
        m_simulator->synthesizer().getAudioParameters();
    audioParams.convolution = static_cast<float>(
        clamp(m_convolutionUser * cutoutScale, 0.0, 4.0));
    m_simulator->synthesizer().setAudioParameters(audioParams);
}

// -----------------------------------------------------------------------------
// v1.8.0: live tuning - turbo pitch, boost trim, audio mixer & spec page
// -----------------------------------------------------------------------------

void EngineSimApplication::applyTurboPitch() {
    if (m_simulator == nullptr) return;
    m_simulator->synthesizer().setTurboPitch(static_cast<float>(m_turboPitch));
}

void EngineSimApplication::applyBoostTrim() {
    if (m_iceEngine == nullptr) return;
    for (int i = 0; i < m_iceEngine->getTurbochargerCount(); ++i) {
        Turbocharger *turbo = m_iceEngine->getTurbocharger(i);
        if (turbo != nullptr) turbo->setBoostTrim(m_boostTrim);
    }
}

// AUDIO mixer page (screen 6): rows 0..5 (volume, convolution, high-frequency
// gain, low-frequency noise, high-frequency noise, simulation frequency).
// These replace the old [Z]/[X]/[C]/[V]/[B]/[N] + wheel hotkeys.
void EngineSimApplication::adjustAudioTrim(int row, int direction) {
    if (m_simulator == nullptr || direction == 0) return;

    Synthesizer::AudioParameters audioParams =
        m_simulator->synthesizer().getAudioParameters();

    switch (row) {
        case 0: // volume (v2.2.0: 1 % steps)
            audioParams.volume = static_cast<float>(
                clamp(audioParams.volume + direction * 0.01));
            m_simulator->synthesizer().setAudioParameters(audioParams);
            break;
        case 1: // convolution (exhaust reverb; 0.01 steps)
            m_convolutionUser = clamp(m_convolutionUser + direction * 0.01, 0.0, 4.0);
            applyConvolution();
            break;
        case 2: // high-frequency gain
            audioParams.dF_F_mix = static_cast<float>(
                clamp(audioParams.dF_F_mix + direction * 0.001, 0.0, 0.01));
            m_simulator->synthesizer().setAudioParameters(audioParams);
            break;
        case 3: // low-frequency noise (1 % steps)
            audioParams.airNoise = static_cast<float>(
                clamp(audioParams.airNoise + direction * 0.01));
            m_simulator->synthesizer().setAudioParameters(audioParams);
            break;
        case 4: // high-frequency noise (1 % steps)
            audioParams.inputSampleNoise = static_cast<float>(
                clamp(audioParams.inputSampleNoise + direction * 0.01));
            m_simulator->synthesizer().setAudioParameters(audioParams);
            break;
        case 5: { // simulation frequency
            double frequency = m_simulator->getSimulationFrequency();
            frequency = (direction > 0) ? frequency * 1.15 : frequency / 1.15;
            m_simulator->setSimulationFrequency(
                clamp(frequency, 400.0, 400000.0));
            break;
        }
        default:
            break;
    }

    m_settingsDirty = true;
}

// v2.2.0: the AUDIO bars are sliders now - clicking / dragging a bar sets the
// value straight from its position (0..1, the same normalized scale the bar
// is drawn in).
void EngineSimApplication::setAudioTrimNormalized(int row, double normalized) {
    if (m_simulator == nullptr || row < 0 || row >= AudioTrimRowCount) return;
    normalized = clamp(normalized, 0.0, 1.0);

    Synthesizer::AudioParameters audioParams =
        m_simulator->synthesizer().getAudioParameters();

    switch (row) {
        case 0: // volume
            audioParams.volume = static_cast<float>(normalized);
            m_simulator->synthesizer().setAudioParameters(audioParams);
            break;
        case 1: // convolution (0..4)
            m_convolutionUser = normalized * 4.0;
            applyConvolution();
            break;
        case 2: // high-frequency gain (0..0.01)
            audioParams.dF_F_mix = static_cast<float>(normalized * 0.01);
            m_simulator->synthesizer().setAudioParameters(audioParams);
            break;
        case 3: // low-frequency noise
            audioParams.airNoise = static_cast<float>(normalized);
            m_simulator->synthesizer().setAudioParameters(audioParams);
            break;
        case 4: // high-frequency noise
            audioParams.inputSampleNoise = static_cast<float>(normalized);
            m_simulator->synthesizer().setAudioParameters(audioParams);
            break;
        case 5: // simulation frequency (log scale, 400 .. 400000 Hz)
            m_simulator->setSimulationFrequency(
                clamp(400.0 * std::pow(1000.0, normalized), 400.0, 400000.0));
            break;
        default:
            break;
    }

    m_settingsDirty = true;
}

double EngineSimApplication::getAudioTrimNormalized(int row) const {
    if (m_simulator == nullptr) return 0.0;

    Synthesizer::AudioParameters audioParams =
        m_simulator->synthesizer().getAudioParameters();

    switch (row) {
        case 0: return clamp((double)audioParams.volume);
        case 1: return clamp(m_convolutionUser / 4.0);
        case 2: return clamp((double)audioParams.dF_F_mix / 0.01);
        case 3: return clamp((double)audioParams.airNoise);
        case 4: return clamp((double)audioParams.inputSampleNoise);
        case 5: {
            const double frequency = m_simulator->getSimulationFrequency();
            return clamp(std::log(std::fmax(400.0, frequency) / 400.0)
                / std::log(1000.0));
        }
        default: return 0.0;
    }
}

std::string EngineSimApplication::getAudioTrimText(int row) const {
    if (m_simulator == nullptr) return "-";

    Synthesizer::AudioParameters audioParams =
        m_simulator->synthesizer().getAudioParameters();
    char buffer[48];

    switch (row) {
        case 0:
            snprintf(buffer, sizeof(buffer), "%.0f %%", audioParams.volume * 100.0);
            return buffer;
        case 1:
            snprintf(buffer, sizeof(buffer), "%.2f", m_convolutionUser);
            return buffer;
        case 2:
            snprintf(buffer, sizeof(buffer), "%.1f", audioParams.dF_F_mix * 1000.0);
            return buffer;
        case 3:
            snprintf(buffer, sizeof(buffer), "%.0f %%", audioParams.airNoise * 100.0);
            return buffer;
        case 4:
            snprintf(buffer, sizeof(buffer), "%.0f %%", audioParams.inputSampleNoise * 100.0);
            return buffer;
        case 5:
            snprintf(buffer, sizeof(buffer), "%.0f HZ",
                (double)m_simulator->getSimulationFrequency());
            return buffer;
        default:
            return "-";
    }
}

double EngineSimApplication::getAudioLevelerNormalized() const {
    if (m_simulator == nullptr) return 0.0;

    Synthesizer::AudioParameters audioParams =
        m_simulator->synthesizer().getAudioParameters();
    const double gain = m_simulator->synthesizer().getLevelerGain();
    return clamp((gain - audioParams.levelerMinGain) / audioParams.levelerMaxGain);
}

// ENGINE SPEC card (screen 7): read-only rows describing the loaded engine.
void EngineSimApplication::getEngineSpec(std::vector<SpecRow> *rows) const {
    rows->clear();
    if (m_iceEngine == nullptr) return;

    auto add = [rows](const std::string &label, const std::string &value) {
        SpecRow row;
        row.label = label;
        row.value = value;
        rows->push_back(row);
    };

    char buffer[160];

    std::string script = getEngineScriptPath();
    const size_t slash = script.find_last_of("/\\");
    if (slash != std::string::npos) script = script.substr(slash + 1);
    add("SCRIPT", script);

    add("CYLINDERS", std::to_string(m_iceEngine->getCylinderCount()));

    snprintf(buffer, sizeof(buffer), "%.0f CC (%.1f L)",
        units::convert(m_iceEngine->getDisplacement(), units::cc),
        units::convert(m_iceEngine->getDisplacement(), units::L));
    add("DISPLACEMENT", buffer);

    if (m_iceEngine->getCylinderBankCount() > 0
        && m_iceEngine->getCrankshaftCount() > 0)
    {
        snprintf(buffer, sizeof(buffer), "%.1f x %.1f MM",
            units::convert(m_iceEngine->getCylinderBank(0)->getBore(), units::mm),
            units::convert(2.0 * m_iceEngine->getCrankshaft(0)->getThrow(), units::mm));
        add("BORE x STROKE", buffer);
    }

    snprintf(buffer, sizeof(buffer), "%.0f RPM", units::toRpm(m_iceEngine->getRedline()));
    add("REDLINE", buffer);

    // Forced induction: one row per enabled turbo / blower (or a single row
    // for NA). Plain engines can carry disabled placeholder turbos, so only
    // the enabled ones are listed.
    int enabledTurbos = 0;
    for (int i = 0; i < m_iceEngine->getTurbochargerCount(); ++i) {
        Turbocharger *turbo = m_iceEngine->getTurbocharger(i);
        if (turbo != nullptr && turbo->isEnabled()) ++enabledTurbos;
    }
    if (enabledTurbos == 0) {
        add("INDUCTION", "NATURALLY ASPIRATED");
    }
    else {
        int shown = 0;
        for (int i = 0; i < m_iceEngine->getTurbochargerCount(); ++i) {
            Turbocharger *turbo = m_iceEngine->getTurbocharger(i);
            if (turbo == nullptr || !turbo->isEnabled()) continue;
            const Turbocharger::Parameters &p = turbo->getParameters();

            std::string type;
            if (p.superchargerType > 0) {
                switch (p.superchargerType) {
                    case 1: type = "ROOTS SUPERCHARGER"; break;
                    case 2: type = "TWIN-SCREW SUPERCHARGER"; break;
                    default: type = "CENTRIFUGAL SUPERCHARGER"; break;
                }
            }
            else if (m_iceEngine->isCompoundTurbo()) type = "COMPOUND TURBO";
            else if (m_iceEngine->isTwincharged()) type = "TWINCHARGED TURBO";
            else if (p.variableGeometry) type = "VARIABLE-GEOMETRY TURBO";
            else if (p.twinScroll) type = "TWIN-SCROLL TURBO";
            else type = "TURBOCHARGER";
            if (p.sequentialRole == 1) type += " (PRIMARY)";
            else if (p.sequentialRole == 2) type += " (SECONDARY)";

            snprintf(buffer, sizeof(buffer), "%s - %.2f BAR",
                type.c_str(), p.maxBoost * turbo->getBoostTrim() / 100000.0);
            const std::string label = (enabledTurbos > 1)
                ? ("INDUCTION [" + std::to_string(shown + 1) + "]")
                : "INDUCTION";
            add(label, buffer);
            ++shown;
        }
    }

    if (m_iceEngine->hasNitrous()) {
        snprintf(buffer, sizeof(buffer), "%.1f KG BOTTLE",
            m_iceEngine->getNitrousCapacity());
        add("NITROUS", buffer);
    }
    if (m_iceEngine->hasWaterMeth()) {
        snprintf(buffer, sizeof(buffer), "%.1f L TANK",
            units::convert(m_iceEngine->getWaterMethRemaining(), units::L));
        add("WATER-METH", buffer);
    }
    if (m_iceEngine->getBoostLimit() > 0.0) {
        snprintf(buffer, sizeof(buffer), "%.2f BAR", m_iceEngine->getBoostLimit() / 100000.0);
        add("OVERBOOST LIMIT", buffer);
    }

    if (m_transmission != nullptr) {
        std::string gearbox = std::to_string(m_transmission->getGearCount()) + "-SPEED";
        if (m_transmission->isAutoShift()) gearbox += " AUTO";
        add("GEARBOX", gearbox);
    }
    if (m_vehicle != nullptr) {
        snprintf(buffer, sizeof(buffer), "%.0f KG", m_vehicle->getMass());
        add("VEHICLE MASS", buffer);
        static const char *kDriveLayouts[] = { "RWD", "FWD", "AWD" };
        const int layoutIndex = (int)m_vehicle->getDriveLayout();
        add("DRIVETRAIN", kDriveLayouts[(layoutIndex >= 0 && layoutIndex <= 2) ? layoutIndex : 0]);
        snprintf(buffer, sizeof(buffer), "%.0f %%", m_vehicle->getTractionControl() * 100.0);
        add("TRACTION CONTROL", buffer);
    }

    snprintf(buffer, sizeof(buffer), "%.0f C", m_iceEngine->getBlockTemperature() - 273.15);
    add("BLOCK TEMPERATURE", buffer);

    if (m_simulator != nullptr) {
        snprintf(buffer, sizeof(buffer), "%.0f HZ",
            (double)m_simulator->getSimulationFrequency());
        add("SIM FREQUENCY", buffer);
    }

    // Live tuning values (v1.8.0).
    snprintf(buffer, sizeof(buffer), "%.2f X", m_turboPitch);
    add("TURBO PITCH", buffer);
    snprintf(buffer, sizeof(buffer), "%.0f %%", m_boostTrim * 100.0);
    add("BOOST TRIM", buffer);
}

// -----------------------------------------------------------------------------
// v2.0.0: career mode - upgrades, events, save file, script editor
// -----------------------------------------------------------------------------

namespace {

struct CareerUpgradeDef {
    const char *name;
    const char *desc;
    int cost;
    unsigned int requires;
};

const CareerUpgradeDef CareerUpgrades[CareerUpCount] = {
    { "TURBOCHARGER", "Unlocks turbocharger(...)", 1200, 0 },
    { "SUPERCHARGER", "Unlocks supercharger(...)", 1400, 0 },
    { "TWIN-SCROLL TURBO", "Unlocks twin_scroll: true", 900, 1u << CareerUpTurbo },
    { "VGT TURBO", "Unlocks variable_geometry: true", 1200, 1u << CareerUpTurbo },
    { "NITROUS", "Unlocks nitrous(...)", 1000, 0 },
    { "WATER-METH", "Unlocks water_meth(...)", 800, 0 },
    { "RACE FUELS", "Unlocks e85_fuel(), race_gas_fuel(), methanol_fuel()", 500, 0 },
    { "TWINCHARGING", "Unlocks twincharged(...) (needs turbo + supercharger)", 2500,
      (1u << CareerUpTurbo) | (1u << CareerUpSupercharger) },
    { "SEQUENTIAL TURBOS", "Unlocks sequential_turbo(...)", 2000, 1u << CareerUpTurbo },
    { "COMPOUND TURBOS", "Unlocks compound_turbo(...)", 2000, 1u << CareerUpTurbo }
};

struct CareerEventDef {
    const char *name;
    const char *desc;
    int reward;
    int type;   // v2.2.0: 0 = dyno pull, 1 = 1/4 mile test-driver run, 2 = 1 mile run
};

const CareerEventDef CareerEvents[] = {
    { "FIRST BOOST", "Dyno pull: 200 hp or more", 800, 0 },
    { "QUICK LAUNCH", "0-60 mph in 6.0 s or less", 1000, 1 },
    { "QUARTER MASTER", "1/4 mile in 13.0 s or less", 1200, 1 },
    { "STOPPING POWER", "60-0 mph in 40 m or less", 600, 1 },
    { "SERIOUS POWER", "Dyno pull: 350 hp or more", 1500, 0 },
    { "MILE RUNNER", "Standing mile in 40.0 s or less", 1000, 2 },
    { "300 CLUB", "0-300 km/h in 30.0 s or less", 2000, 2 },
    { "FIVE HUNDRED", "Dyno pull: 500 hp or more", 3000, 0 }
};

const int CareerEventCount = (int)(sizeof(CareerEvents) / sizeof(CareerEvents[0]));

// v2.2.0: a finished mission pays this fraction of the reward again when the
// event is already done (so the test driver can grind for the next upgrade /
// the second car).
const int CareerRepeatDivisor = 5;

// v2.2.0: the garage. CAR 2 is bought with credits; it has its own stock
// script (same template, different engine + car), its own tune values
// (career.txt keys prefixed "c2.") and its own builder defaults.
struct CareerCarDef {
    const char *name;
    int price;
    const char *stockFile;
    const char *carFile;
};

const CareerCarDef CareerCars[] = {
    { "HONDA B18C5 [VTEC, I4]", 0, "career_car_stock.mr", "career_car.mr" },
    { "HONDA B20 [STROKER, I4]", 12000, "career_car2_stock.mr", "career_car2.mr" }
};

const int CareerCarCount = (int)(sizeof(CareerCars) / sizeof(CareerCars[0]));

// The parts the editor rejects until their upgrade is bought: token found in
// the script -> required upgrade.
struct CareerLockDef {
    const char *token;
    int upgrade;
};

const CareerLockDef CareerLocks[] = {
    { "turbocharger(", CareerUpTurbo },
    { "supercharger(", CareerUpSupercharger },
    { "twincharged(", CareerUpTwincharged },
    { "sequential_turbo(", CareerUpSequential },
    { "compound_turbo(", CareerUpCompound },
    { "nitrous(", CareerUpNitrous },
    { "water_meth(", CareerUpWaterMeth },
    { "e85_fuel(", CareerUpFuels },
    { "race_gas_fuel(", CareerUpFuels },
    { "methanol_fuel(", CareerUpFuels },
    { "twin_scroll:", CareerUpTwinScroll },
    { "variable_geometry:", CareerUpVgt }
};

const int CareerLockCount = (int)(sizeof(CareerLocks) / sizeof(CareerLocks[0]));

} // anonymous namespace

std::string EngineSimApplication::getCareerSavePath() const {
    std::string path = m_settingsPath;
    const size_t slash = path.find_last_of("/\\");
    const std::string dir = (slash == std::string::npos) ? "" : path.substr(0, slash + 1);
    return dir + "career.txt";
}

void EngineSimApplication::loadCareer() {
    m_careerCredits = 1500;
    m_careerUpgrades = 0;
    m_careerEventsDone = 0;
    m_careerGuide = true;
    m_careerCar = 0;
    m_careerCarsOwned = 1;
    m_careerTune.clear();

    std::ifstream file(getCareerSavePath());
    if (!file.is_open()) return;

    std::string line;
    while (std::getline(file, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq);
        const double value = std::atof(line.c_str() + eq + 1);
        if (key == "credits") m_careerCredits = (int)value;
        else if (key == "upgrades") m_careerUpgrades = (unsigned int)value;
        else if (key == "events") m_careerEventsDone = (unsigned int)value;
        else if (key == "guide") m_careerGuide = (value > 0.5);
        else if (key == "car") m_careerCar = (int)value;
        else if (key == "cars") m_careerCarsOwned = (unsigned int)value;
        else if (key.compare(0, 5, "tune.") == 0) m_careerTune[key.substr(5)] = (float)value;
    }

    // v2.2.0: the current car has to be a valid, owned car.
    if (m_careerCar < 0 || m_careerCar >= CareerCarCount) m_careerCar = 0;
    if ((m_careerCarsOwned & (1u << m_careerCar)) == 0) m_careerCar = 0;
}

void EngineSimApplication::saveCareer() {
    std::ofstream file(getCareerSavePath(), std::ios::out);
    if (!file.is_open()) return;
    file << "# ES2D Turbo Version career save - safe to delete (resets the career)\n";
    file << "credits=" << m_careerCredits << "\n";
    file << "upgrades=" << m_careerUpgrades << "\n";
    file << "events=" << m_careerEventsDone << "\n";
    file << "guide=" << (m_careerGuide ? 1 : 0) << "\n";
    file << "car=" << m_careerCar << "\n";
    file << "cars=" << m_careerCarsOwned << "\n";
    for (const auto &entry : m_careerTune) {
        file << "tune." << entry.first << "=" << entry.second << "\n";
    }
}

float EngineSimApplication::getCareerTune(const std::string &id, float defaultValue) const {
    const auto it = m_careerTune.find(id);
    return (it != m_careerTune.end()) ? it->second : defaultValue;
}

void EngineSimApplication::setCareerTune(const std::string &id, float value) {
    m_careerTune[id] = value;
    saveCareer();
}

void EngineSimApplication::resetCareerTune() {
    // v2.2.0: only the current car's values (CAR 2's keys are prefixed "c2.").
    for (auto it = m_careerTune.begin(); it != m_careerTune.end(); ) {
        const bool car2Key = it->first.rfind("c2.", 0) == 0;
        const bool mine = (m_careerCar == 0) ? !car2Key : car2Key;
        if (mine) it = m_careerTune.erase(it);
        else ++it;
    }
    saveCareer();
}

int EngineSimApplication::getUpgradeCount() const { return CareerUpCount; }

bool EngineSimApplication::isUpgradeAvailable(int index) const {
    if (index < 0 || index >= CareerUpCount) return false;
    const unsigned int req = CareerUpgrades[index].requires;
    return (m_careerUpgrades & req) == req;
}

EngineSimApplication::CareerUpgradeInfo EngineSimApplication::getUpgradeInfo(int index) const {
    CareerUpgradeInfo info;
    if (index < 0 || index >= CareerUpCount) return info;
    info.name = CareerUpgrades[index].name;
    info.desc = CareerUpgrades[index].desc;
    info.cost = CareerUpgrades[index].cost;
    info.owned = isUpgradeOwned(index);
    info.available = isUpgradeAvailable(index);
    return info;
}

bool EngineSimApplication::buyUpgrade(int index) {
    if (index < 0 || index >= CareerUpCount) return false;
    if (isUpgradeOwned(index) || !isUpgradeAvailable(index)) return false;
    if (m_careerCredits < CareerUpgrades[index].cost) return false;
    m_careerCredits -= CareerUpgrades[index].cost;
    m_careerUpgrades |= (1u << index);
    saveCareer();
    return true;
}

int EngineSimApplication::getCareerEventCount() const { return CareerEventCount; }

EngineSimApplication::CareerEventInfo EngineSimApplication::getCareerEventInfo(int index) const {
    CareerEventInfo info;
    if (index < 0 || index >= CareerEventCount) return info;
    info.name = CareerEvents[index].name;
    info.desc = CareerEvents[index].desc;
    info.reward = CareerEvents[index].reward;
    info.done = (m_careerEventsDone & (1u << index)) != 0;
    return info;
}

void EngineSimApplication::toggleCareerGuide() {
    m_careerGuide = !m_careerGuide;
    saveCareer();
}

bool EngineSimApplication::careerEventQualified(int index) const {
    switch (index) {
        case 0: return (m_dynoRun.peakPower / 745.7) >= 200.0;
        case 1: return m_pbZeroSixty > 0.0 && m_pbZeroSixty <= 6.0;
        case 2: return m_pbQuarterTime > 0.0 && m_pbQuarterTime <= 13.0;
        case 3: return m_pbBraking > 0.0 && m_pbBraking <= 40.0;
        case 4: return (m_dynoRun.peakPower / 745.7) >= 350.0;
        case 5: return m_pbMileTime > 0.0 && m_pbMileTime <= 40.0;
        case 6: return m_pbZero300 > 0.0 && m_pbZero300 <= 30.0;
        case 7: return (m_dynoRun.peakPower / 745.7) >= 500.0;
        default: return false;
    }
}

void EngineSimApplication::careerCheckEvents() {
    if (m_gameMode != GameMode::Career) return;

    for (int index = 0; index < CareerEventCount; ++index) {
        if (!careerEventQualified(index)) continue;
        const unsigned int bit = 1u << index;
        if (m_careerEventsDone & bit) continue;
        m_careerEventsDone |= bit;
        m_careerCredits += CareerEvents[index].reward;
        saveCareer();
        char buffer[128];
        snprintf(buffer, sizeof(buffer), "EVENT COMPLETE: %s  +$%d",
            CareerEvents[index].name, CareerEvents[index].reward);
        if (m_infoCluster != nullptr) m_infoCluster->setLogMessage(buffer);
    }
}

// -----------------------------------------------------------------------------
// v2.2.0: missions - the TEST DRIVER runs an event for you. [RUN] in the
// career hub starts the right run (dyno pull / 1/4 mile / 1 mile); the run
// result completes the event, and a run of an already-completed event pays a
// repeat bounty (reward / CareerRepeatDivisor).
// -----------------------------------------------------------------------------

void EngineSimApplication::startCareerMission(int index) {
    if (m_gameMode != GameMode::Career) return;
    if (index < 0 || index >= CareerEventCount) return;

    m_careerMission = index;
    const CareerEventDef &event = CareerEvents[index];

    // Watch the run on the dash.
    m_screen = 0;

    if (event.type == 0) {
        // DYNO PULL: test driver state 5 cranks the engine, then engages the
        // dynamometer and holds full throttle until the sweep reaches the
        // redline.
        if (!m_testDriver) m_testDriverPrevAutoShift = m_autoShift;
        m_testDriver = true;
        m_testDriverState = 5;
        m_testDriverTimer = 0.0;
        m_infoCluster->setLogMessage(std::string("MISSION: ") + event.name + " - DYNO PULL");
    }
    else {
        // ACCELERATION RUN: the normal test driver flow on the mission's
        // distance (1/4 mile for the short runs, 1 mile for mile / 0-300).
        if (!m_testDriver) {
            m_testDriverPrevAutoShift = m_autoShift;
            m_autoShift = true;
        }
        m_careerMissionPrevDistance = m_driverDistance;
        m_driverDistance = (event.type == 2) ? 2 : 0;
        // v2.2.0: a mission is always a standing start - rolling runs do not
        // set PBs (and the mission could never pass).
        m_careerMissionPrevRolling = m_driverRollingKmh;
        m_driverRollingKmh = 0.0;
        m_testDriver = true;
        m_testDriverState = 0;
        m_testDriverTimer = 0.0;
        m_infoCluster->setLogMessage(std::string("MISSION: ") + event.name + " - TEST DRIVER RUN");
    }
}

void EngineSimApplication::careerMissionFinished() {
    if (m_gameMode != GameMode::Career || m_careerMission < 0) return;

    const int index = m_careerMission;
    m_careerMission = -1;

    if (CareerEvents[index].type != 0) {
        m_driverDistance = m_careerMissionPrevDistance;
        m_driverRollingKmh = m_careerMissionPrevRolling;
    }

    const unsigned int bit = 1u << index;
    const bool wasDone = (m_careerEventsDone & bit) != 0;
    careerCheckEvents();

    if (!wasDone && (m_careerEventsDone & bit)) return;   // full reward paid above
    if (!careerEventQualified(index)) {
        if (m_infoCluster != nullptr) {
            m_infoCluster->setLogMessage(
                std::string("MISSION FAILED: ") + CareerEvents[index].name + " - TARGET NOT MET");
        }
        return;
    }

    // Already completed: pay the repeat bounty.
    int payout = CareerEvents[index].reward / CareerRepeatDivisor;
    if (payout < 50) payout = 50;
    m_careerCredits += payout;
    saveCareer();
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "MISSION REPEAT: %s  +$%d",
        CareerEvents[index].name, payout);
    if (m_infoCluster != nullptr) m_infoCluster->setLogMessage(buffer);
}

// -----------------------------------------------------------------------------
// v2.2.0: the garage - buy / switch cars (each car has its own stock script,
// script copy and tune values).
// -----------------------------------------------------------------------------

std::string EngineSimApplication::getCareerCarPrefix() const {
    if (m_careerCar <= 0) return "";
    return "c" + std::to_string(m_careerCar + 1) + ".";
}

std::string EngineSimApplication::getCareerCarName() const {
    const int car = (m_careerCar >= 0 && m_careerCar < CareerCarCount) ? m_careerCar : 0;
    return CareerCars[car].name;
}

int EngineSimApplication::getCareerCarCount() const { return CareerCarCount; }

EngineSimApplication::CareerCarInfo EngineSimApplication::getCareerCarInfo(int index) const {
    CareerCarInfo info;
    if (index < 0 || index >= CareerCarCount) return info;
    info.name = CareerCars[index].name;
    info.price = CareerCars[index].price;
    info.owned = (m_careerCarsOwned & (1u << index)) != 0;
    info.current = (index == m_careerCar);
    return info;
}

bool EngineSimApplication::buyCareerCar(int index) {
    if (index < 0 || index >= CareerCarCount) return false;
    if (m_careerCarsOwned & (1u << index)) return false;
    if (m_careerCredits < CareerCars[index].price) return false;

    m_careerCredits -= CareerCars[index].price;
    m_careerCarsOwned |= (1u << index);
    saveCareer();
    return true;
}

bool EngineSimApplication::selectCareerCar(int index) {
    if (index < 0 || index >= CareerCarCount) return false;
    if ((m_careerCarsOwned & (1u << index)) == 0) return false;
    if (index == m_careerCar) return true;

    m_careerCar = index;
    saveCareer();

    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path carPath(getCareerScriptPath());
    const fs::path stockPath(getCareerStockPath());
    if (!fs::exists(carPath, ec)) {
        fs::create_directories(carPath.parent_path(), ec);
        fs::copy_file(stockPath, carPath, fs::copy_options::overwrite_existing, ec);
    }

    loadEngineScriptFile(carPath.string());
    return true;
}

void EngineSimApplication::enterCreativeMode() {
    m_gameMode = GameMode::Creative;
    m_screen = 0;
    loadScript();   // the startup script (assets/main.mr)
    if (m_infoCluster != nullptr) m_infoCluster->setLogMessage("CREATIVE MODE");
}

void EngineSimApplication::enterCareerMode() {
    m_gameMode = GameMode::Career;
    m_careerMission = -1;
    loadCareer();

    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path carPath(getCareerScriptPath());
    const fs::path stockPath(getCareerStockPath());
    if (!fs::exists(carPath, ec)) {
        fs::create_directories(carPath.parent_path(), ec);
        fs::copy_file(stockPath, carPath, fs::copy_options::overwrite_existing, ec);
    }

    loadEngineScriptFile(carPath.string());
    m_screen = ScreenCareer;
    if (m_infoCluster != nullptr) {
        m_infoCluster->setLogMessage("CAREER MODE - TUNE, RUN MISSIONS, BUY UPGRADES AND CARS");
    }
}

void EngineSimApplication::openMainMenu() {
    m_screen = ScreenMainMenu;
}

std::string EngineSimApplication::getCareerScriptPath() const {
    namespace fs = std::filesystem;
    const int car = (m_careerCar >= 0 && m_careerCar < CareerCarCount) ? m_careerCar : 0;
    return (fs::path(m_assetPath) / "career" / CareerCars[car].carFile).string();
}

std::string EngineSimApplication::getCareerStockPath() const {
    namespace fs = std::filesystem;
    const int car = (m_careerCar >= 0 && m_careerCar < CareerCarCount) ? m_careerCar : 0;
    return (fs::path(m_assetPath) / "career" / CareerCars[car].stockFile).string();
}

std::string EngineSimApplication::getEditorScriptPath() const {
    namespace fs = std::filesystem;
    return (fs::path(m_assetPath) / "sandbox" / "editor_car.mr").string();
}

void EngineSimApplication::enterScriptEditor() {
    m_gameMode = GameMode::Editor;
    openEditor();
}

void EngineSimApplication::openBuilder() {
    if (m_builderPanel != nullptr) m_builderPanel->open();
    m_screen = ScreenBuilder;
}

void EngineSimApplication::openEditor() {
    namespace fs = std::filesystem;

    // The sandbox editor works on its own copy of the stock car script
    // (always CAR 1's stock script, whatever car the career is on).
    const std::string sandboxStock =
        (fs::path(m_assetPath) / "career" / CareerCars[0].stockFile).string();
    const std::string path = getEditorScriptPath();
    std::error_code ec;
    if (!fs::exists(path, ec)) {
        fs::create_directories(fs::path(path).parent_path(), ec);
        fs::copy_file(sandboxStock, path, fs::copy_options::overwrite_existing, ec);
    }

    std::string text;
    {
        std::ifstream in(path);
        if (in.is_open()) {
            std::ostringstream ss;
            ss << in.rdbuf();
            text = ss.str();
        }
    }
    if (text.empty()) {
        std::ifstream stock(sandboxStock);
        if (stock.is_open()) {
            std::ostringstream ss;
            ss << stock.rdbuf();
            text = ss.str();
        }
    }

    if (m_editorPanel != nullptr) m_editorPanel->openText(text);
    m_screen = ScreenEditor;
}

bool EngineSimApplication::editorApplyScript(const std::string &text, std::string *message) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const std::string path = getEditorScriptPath();
    fs::create_directories(fs::path(path).parent_path(), ec);

    // Keep the previous script: restored if the new text fails to compile.
    std::string previous;
    {
        std::ifstream in(path);
        if (in.is_open()) {
            std::ostringstream ss;
            ss << in.rdbuf();
            previous = ss.str();
        }
    }

    {
        std::ofstream out(path, std::ios::out | std::ios::binary);
        if (!out.is_open()) {
            if (message != nullptr) *message = "COULD NOT WRITE editor_car.mr";
            return false;
        }
        out << text;
    }

    if (!loadEngineScriptFile(path)) {
        if (!previous.empty()) {
            std::ofstream out(path, std::ios::out | std::ios::binary);
            if (out.is_open()) out << previous;
        }
        if (message != nullptr) *message = "COMPILE FAILED - SEE error_log.log";
        return false;
    }

    if (message != nullptr) *message = "SCRIPT APPLIED - ENGINE LOADED";
    return true;
}

void EngineSimApplication::editorResetScript() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const std::string path = getEditorScriptPath();
    fs::create_directories(fs::path(path).parent_path(), ec);
    fs::copy_file(
        (fs::path(m_assetPath) / "career" / CareerCars[0].stockFile).string(),
        path, fs::copy_options::overwrite_existing, ec);
    loadEngineScriptFile(path);
}

bool EngineSimApplication::careerValidateScript(const std::string &text, std::string *message) const {
    // Strip line comments so commented-out parts do not count.
    std::string code;
    code.reserve(text.size());
    bool inString = false;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '"') { inString = !inString; code += c; continue; }
        if (!inString && c == '/' && i + 1 < text.size() && text[i + 1] == '/') {
            while (i < text.size() && text[i] != '\n') ++i;
            code += '\n';
            continue;
        }
        code += c;
    }

    for (int i = 0; i < CareerLockCount; ++i) {
        if (code.find(CareerLocks[i].token) == std::string::npos) continue;
        const int upgrade = CareerLocks[i].upgrade;
        if (isUpgradeOwned(upgrade)) continue;
        if (message != nullptr) {
            *message = std::string("LOCKED PART: ") + CareerUpgrades[upgrade].name
                + " - BUY IT IN THE CAREER GARAGE";
        }
        return false;
    }
    return true;
}

bool EngineSimApplication::careerApplyScript(const std::string &text, std::string *message) {
    std::string locked;
    if (!careerValidateScript(text, &locked)) {
        if (message != nullptr) *message = locked;
        return false;
    }

    // Keep the previous working copy: restored if the new text fails to compile.
    std::string previous;
    {
        std::ifstream in(getCareerScriptPath());
        if (in.is_open()) {
            std::ostringstream ss;
            ss << in.rdbuf();
            previous = ss.str();
        }
    }

    // Save the working copy.
    {
        std::ofstream out(getCareerScriptPath(), std::ios::out | std::ios::binary);
        if (!out.is_open()) {
            if (message != nullptr) *message = "COULD NOT WRITE career_car.mr";
            return false;
        }
        out << text;
    }

    if (!loadEngineScriptFile(getCareerScriptPath())) {
        // Compile failed: put the previous script back (the engine keeps
        // running it) and keep the player's text in the editor.
        if (!previous.empty()) {
            std::ofstream out(getCareerScriptPath(), std::ios::out | std::ios::binary);
            if (out.is_open()) out << previous;
        }
        if (message != nullptr) *message = "COMPILE FAILED - SEE error_log.log";
        return false;
    }

    careerCheckEvents();
    if (message != nullptr) *message = "SCRIPT APPLIED - ENGINE LOADED";
    return true;
}

void EngineSimApplication::careerResetScript() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path assets = fs::path(m_assetPath);
    fs::copy_file(assets / "career" / "career_car_stock.mr",
        assets / "career" / "career_car.mr", fs::copy_options::overwrite_existing, ec);
    loadEngineScriptFile(getCareerScriptPath());
}

void EngineSimApplication::loadSettings() {
    m_settingsEnginePath.clear();
    m_savedVolume = -1.0;
    m_savedConvolution = -1.0;
    m_savedHfGain = -1.0;
    m_savedLfNoise = -1.0;
    m_savedHfNoise = -1.0;
    m_savedSimFrequency = -1.0;
    m_savedAutoShift = -1;
    m_savedExhaustCutout = -1;
    m_savedTurboPitch = -1.0;
    m_savedBoostTrim = -1.0;
    m_savedDriverLaunchRpm = -1.0;
    m_savedDriverShiftRpm = -1.0;
    m_savedDriverDistance = -1;
    m_savedDriverRollingKmh = -1.0;

    std::ifstream file(m_settingsPath);
    if (!file.is_open()) return;

    auto trim = [](std::string s) {
        const size_t first = s.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return std::string();
        const size_t last = s.find_last_not_of(" \t\r\n");
        return s.substr(first, last - first + 1);
    };
    auto toNumber = [](const std::string &s, double fallback) {
        try { return std::stod(s); }
        catch (...) { return fallback; }
    };

    std::string line;
    while (std::getline(file, line)) {
        const size_t equals = line.find('=');
        if (equals == std::string::npos) continue;

        const std::string key = trim(line.substr(0, equals));
        const std::string value = trim(line.substr(equals + 1));
        if (key.empty() || value.empty()) continue;

        if (key == "engine") m_settingsEnginePath = value;
        else if (key == "volume")
            m_savedVolume = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "convolution")
            m_savedConvolution = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "hf_gain")
            m_savedHfGain = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "lf_noise")
            m_savedLfNoise = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "hf_noise")
            m_savedHfNoise = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "sim_frequency")
            m_savedSimFrequency = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "auto_shift")
            m_savedAutoShift = (toNumber(value, -1.0) > 0.5) ? 1 : 0;
        else if (key == "exhaust_cutout")
            m_savedExhaustCutout = (toNumber(value, -1.0) > 0.5) ? 1 : 0;
        else if (key == "consequences")
            m_savedConsequences = (toNumber(value, -1.0) > 0.5) ? 1 : 0;
        else if (key == "traction_control")
            m_savedTractionControl = std::fmax(0.0,
                std::fmin(1.0, toNumber(value, -1.0)));
        else if (key == "turbo_pitch")
            m_savedTurboPitch = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "boost_trim")
            m_savedBoostTrim = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "driver_launch_rpm")
            m_savedDriverLaunchRpm = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "driver_shift_rpm")
            m_savedDriverShiftRpm = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "driver_distance")
            m_savedDriverDistance = (int)toNumber(value, -1.0);
        else if (key == "driver_rolling_kmh")
            m_savedDriverRollingKmh = std::fmax(0.0, toNumber(value, -1.0));
        else if (key == "theme") {
            // Themes are saved by name (a file in assets/themes); older
            // versions saved an index into the built-in palette table.
            const int idx = (int)toNumber(value, -999.0);
            if (idx != -999) {
                m_savedThemeName = (idx >= 0 && idx < ThemeCount)
                    ? ThemePresets[idx].name : "";
            }
            else {
                m_savedThemeName = value;
            }
        }
        else if (key == "layout") {
            // Layouts are saved by name (built-in preset name or the name
            // derived from a custom assets/layouts/*.layout file); older
            // versions saved a preset index.
            const int idx = (int)toNumber(value, -999.0);
            if (idx != -999) {
                m_savedLayoutName = (idx >= 0 && idx < LayoutCount)
                    ? LayoutPresets[idx].name : "";
            }
            else {
                m_savedLayoutName = value;
            }
        }
    }
}

void EngineSimApplication::saveSettings() {
    std::ofstream file(m_settingsPath, std::ios::out);
    if (!file.is_open()) return;

    file << "# ES2D Turbo Version settings - saved by the game, safe to delete.\n";
    file << "engine=" << m_loadedEngineScript << "\n";

    if (m_simulator != nullptr) {
        Synthesizer::AudioParameters audioParams =
            m_simulator->synthesizer().getAudioParameters();
        file << "volume=" << audioParams.volume << "\n";
        file << "convolution=" << m_convolutionUser << "\n";
        file << "hf_gain=" << audioParams.dF_F_mix << "\n";
        file << "lf_noise=" << audioParams.airNoise << "\n";
        file << "hf_noise=" << audioParams.inputSampleNoise << "\n";
        file << "sim_frequency=" << m_simulator->getSimulationFrequency() << "\n";
    }

    file << "auto_shift=" << (m_autoShift ? 1 : 0) << "\n";
    file << "exhaust_cutout=" << (m_exhaustCutout ? 1 : 0) << "\n";
    file << "consequences=" << (m_consequences ? 1 : 0) << "\n";
    file << "turbo_pitch=" << m_turboPitch << "\n";
    file << "boost_trim=" << m_boostTrim << "\n";
    file << "driver_launch_rpm=" << m_driverLaunchRpm << "\n";
    file << "driver_shift_rpm=" << m_driverShiftRpm << "\n";
    file << "driver_distance=" << m_driverDistance << "\n";
    file << "driver_rolling_kmh=" << m_driverRollingKmh << "\n";
    if (m_vehicle != nullptr) {
        file << "traction_control=" << m_vehicle->getTractionControl() << "\n";
    }
    else if (m_savedTractionControl >= 0.0) {
        file << "traction_control=" << m_savedTractionControl << "\n";
    }
    if (!m_savedThemeName.empty()) {
        file << "theme=" << m_savedThemeName << "\n";
    }
    if (!m_savedLayoutName.empty()) {
        file << "layout=" << m_savedLayoutName << "\n";
    }
}

// -----------------------------------------------------------------------------
// Themes, layouts ([F4] / [F5]) and the demo engine picker ([ / ])
// -----------------------------------------------------------------------------

namespace {

// "night_vision" -> "Night Vision"
std::string NameFromStem(const std::string &stem) {
    std::string name;
    bool capitalize = true;
    for (char c : stem) {
        if (c == '_' || c == '-' || c == ' ') {
            name += ' ';
            capitalize = true;
        }
        else if (capitalize) {
            name += (char)std::toupper((unsigned char)c);
            capitalize = false;
        }
        else {
            name += c;
        }
    }
    return name;
}

struct DashElementName {
    DashElement id;
    const char *name;
};

const DashElementName DashElementNames[] = {
    { DashElement::EngineView, "engine_view" },
    { DashElement::RightCluster, "right_cluster" },
    { DashElement::OscCluster, "osc_cluster" },
    { DashElement::PerfCluster, "perf_cluster" },
    { DashElement::LoadCluster, "load_cluster" },
    { DashElement::MixerCluster, "mixer_cluster" },
    { DashElement::InfoCluster, "info_cluster" },
    { DashElement::Tach, "tach" },
    { DashElement::Speed, "speed" },
    { DashElement::Ignition, "ignition" },
    { DashElement::Throttle, "throttle" },
    { DashElement::Manifold, "manifold" },
    { DashElement::Boost, "boost" },
    { DashElement::AirScfm, "air_scfm" },
    { DashElement::VolEff, "vol_eff" },
    { DashElement::Egt, "egt" },
    { DashElement::Backpressure, "backpressure" },
    { DashElement::Nitrous, "nitrous" },
    { DashElement::Afr, "afr" },
    { DashElement::Fuel, "fuel" },
    { DashElement::PerfFps, "perf_fps" },
    { DashElement::PerfRtDt, "perf_rt_dt" },
    { DashElement::PerfInvSpeed, "perf_inv_speed" },
    { DashElement::PerfLatency, "perf_latency" },
    { DashElement::PerfInBuffer, "perf_in_buffer" },
    { DashElement::PerfFrequency, "perf_frequency" },
    { DashElement::LoadIndicators, "load_indicators" },
    { DashElement::LoadClutch, "load_clutch" },
    { DashElement::LoadGear, "load_gear" },
    { DashElement::LoadDynoSpeed, "load_dyno_speed" },
    { DashElement::LoadTorque, "load_torque" },
    { DashElement::LoadPower, "load_power" },
    { DashElement::MixerVol, "mixer_vol" },
    { DashElement::MixerConv, "mixer_conv" },
    { DashElement::MixerHfGain, "mixer_hf_gain" },
    { DashElement::MixerLfNoise, "mixer_lf_noise" },
    { DashElement::MixerHfNoise, "mixer_hf_noise" },
    { DashElement::MixerLevel, "mixer_level" },
};

int FindDashElementId(const std::string &name) {
    for (const DashElementName &e : DashElementNames) {
        if (name == e.name) return (int)e.id;
    }
    return -1;
}

// The cluster a gauge/readout belongs to (-1 for the blocks themselves):
// used to hand the cluster's accent colour down to its children.
int DashElementParent(DashElement id) {
    switch (id) {
        case DashElement::Tach:
        case DashElement::Speed:
        case DashElement::Ignition:
        case DashElement::Throttle:
        case DashElement::Manifold:
        case DashElement::Boost:
        case DashElement::AirScfm:
        case DashElement::VolEff:
        case DashElement::Egt:
        case DashElement::Backpressure:
        case DashElement::Nitrous:
        case DashElement::Afr:
        case DashElement::Fuel:
            return (int)DashElement::RightCluster;

        case DashElement::PerfFps:
        case DashElement::PerfRtDt:
        case DashElement::PerfInvSpeed:
        case DashElement::PerfLatency:
        case DashElement::PerfInBuffer:
        case DashElement::PerfFrequency:
            return (int)DashElement::PerfCluster;

        case DashElement::LoadIndicators:
        case DashElement::LoadClutch:
        case DashElement::LoadGear:
        case DashElement::LoadDynoSpeed:
        case DashElement::LoadTorque:
        case DashElement::LoadPower:
            return (int)DashElement::LoadCluster;

        case DashElement::MixerVol:
        case DashElement::MixerConv:
        case DashElement::MixerHfGain:
        case DashElement::MixerLfNoise:
        case DashElement::MixerHfNoise:
        case DashElement::MixerLevel:
            return (int)DashElement::MixerCluster;

        default:
            return -1;
    }
}

// Signature of the theme folder (file names, sizes, write times): when it
// changes, the theme .mr files are recompiled on the next STYLE screen open
// (v1.7.0 hot reload).
std::string ThemeFolderSignature(const std::string &assetPath) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path themeDir = fs::path(assetPath) / "themes";

    std::vector<fs::path> files;
    for (fs::directory_iterator it(themeDir, ec), end;
        !ec && it != end;
        it.increment(ec))
    {
        if (it->path().extension() == ".mr") files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());

    std::string signature;
    for (const fs::path &file : files) {
        std::error_code statEc;
        const auto size = fs::file_size(file, statEc);
        const auto writeTime = fs::last_write_time(file, statEc);
        signature += file.filename().string();
        signature += '|';
        signature += std::to_string((unsigned long long)size);
        signature += '|';
        signature += std::to_string((long long)writeTime.time_since_epoch().count());
        signature += ';';
    }
    return signature;
}

} // anonymous namespace

void EngineSimApplication::applyThemeSettings(const ApplicationSettings &s) {
    m_applicationSettings.colorBackground = s.colorBackground;
    m_applicationSettings.colorForeground = s.colorForeground;
    m_applicationSettings.colorShadow = s.colorShadow;
    m_applicationSettings.colorHighlight1 = s.colorHighlight1;
    m_applicationSettings.colorHighlight2 = s.colorHighlight2;
    m_applicationSettings.colorPink = s.colorPink;
    m_applicationSettings.colorRed = s.colorRed;
    m_applicationSettings.colorOrange = s.colorOrange;
    m_applicationSettings.colorYellow = s.colorYellow;
    m_applicationSettings.colorBlue = s.colorBlue;
    m_applicationSettings.colorGreen = s.colorGreen;

    m_background = ysColor::srgbiToLinear(s.colorBackground);
    m_foreground = ysColor::srgbiToLinear(s.colorForeground);
    m_shadow = ysColor::srgbiToLinear(s.colorShadow);
    m_highlight1 = ysColor::srgbiToLinear(s.colorHighlight1);
    m_highlight2 = ysColor::srgbiToLinear(s.colorHighlight2);
    m_pink = ysColor::srgbiToLinear(s.colorPink);
    m_red = ysColor::srgbiToLinear(s.colorRed);
    m_orange = ysColor::srgbiToLinear(s.colorOrange);
    m_yellow = ysColor::srgbiToLinear(s.colorYellow);
    m_blue = ysColor::srgbiToLinear(s.colorBlue);
    m_green = ysColor::srgbiToLinear(s.colorGreen);
}

void EngineSimApplication::scanThemes() {
    // Hot reload (v1.7.0): only recompile when the theme folder changed
    // (file names, sizes or timestamps); otherwise keep the compiled list.
    const std::string signature = ThemeFolderSignature(m_assetPath);
    if (m_themesScanned && signature == m_themeListSignature) return;

    m_themesScanned = true;
    m_themeListSignature = signature;
    m_themes.clear();

    namespace fs = std::filesystem;
    const fs::path assetsRoot(m_assetPath);
    std::error_code ec;
    const fs::path themeDir = assetsRoot / "themes";

    std::vector<fs::path> files;
    for (fs::directory_iterator it(themeDir, ec), end;
        !ec && it != end;
        it.increment(ec))
    {
        if (it->path().extension() == ".mr") files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());

    const fs::path probePath = assetsRoot / "_theme_probe.mr";
    for (const fs::path &file : files) {
        // Find the theme's public node (the stock themes name it
        // use_<name>_theme; any "public node <name>" works).
        std::string nodeName;
        {
            std::ifstream in(file);
            std::string line;
            while (std::getline(in, line)) {
                const size_t pos = line.find("public node");
                if (pos == std::string::npos) continue;

                size_t i = pos + 11;
                while (i < line.size() && std::isspace((unsigned char)line[i])) ++i;
                while (i < line.size()
                    && (std::isalnum((unsigned char)line[i]) || line[i] == '_'))
                {
                    nodeName += line[i++];
                }
                break;
            }
        }
        if (nodeName.empty()) continue;

        const std::string relative =
            file.lexically_relative(assetsRoot).generic_string();
        {
            std::ofstream probe(probePath, std::ios::out);
            if (!probe.is_open()) continue;
            probe << "import \"" << relative << "\"\n\n" << nodeName << "()\n";
        }

        ThemeEntry entry;
        entry.file = relative;
        entry.name = NameFromStem(file.stem().string());

        es_script::Compiler compiler;
        compiler.initialize();
        if (compiler.compile(probePath.string().c_str())) {
            const es_script::Compiler::Output output = compiler.execute();
            entry.settings = output.applicationSettings;
            m_themes.push_back(entry);
        }
        compiler.destroy();
    }

    std::error_code removeEc;
    fs::remove(probePath, removeEc);

    // Fall back to the built-in palettes if no theme files could be read.
    if (m_themes.empty()) {
        for (int i = 0; i < ThemeCount; ++i) {
            const ThemePreset &t = ThemePresets[i];
            ThemeEntry entry;
            entry.name = t.name;
            entry.file = "(built-in)";

            ApplicationSettings &s = entry.settings;
            s.colorBackground = t.background;
            s.colorForeground = t.foreground;
            s.colorShadow = t.shadow;
            s.colorHighlight1 = t.highlight1;
            s.colorHighlight2 = t.highlight2;
            s.colorPink = t.pink;
            s.colorRed = t.red;
            s.colorOrange = t.orange;
            s.colorYellow = t.yellow;
            s.colorBlue = t.blue;
            s.colorGreen = t.green;

            m_themes.push_back(entry);
        }
    }
}

int EngineSimApplication::matchThemeByColors() const {
    for (int i = 0; i < (int)m_themes.size(); ++i) {
        const ApplicationSettings &s = m_themes[i].settings;
        if (m_applicationSettings.colorBackground == s.colorBackground
            && m_applicationSettings.colorForeground == s.colorForeground
            && m_applicationSettings.colorOrange == s.colorOrange)
        {
            return i;
        }
    }
    return -1;
}

void EngineSimApplication::selectThemeByIndex(int index) {
    scanThemes();
    if (index < 0 || index >= (int)m_themes.size()) return;

    m_themeIndex = index;
    m_savedThemeName = m_themes[m_themeIndex].name;
    applyThemeSettings(m_themes[m_themeIndex].settings);
    m_settingsDirty = true;

    // Picking a card on the STYLE screen returns to the dash (v1.7.1).
    m_screen = 0;

    // Rebuild the UI so every gauge picks up the new palette.
    refreshUserInterface();

    if (m_infoCluster != nullptr) {
        m_infoCluster->setLogMessage(std::string("THEME ")
            + std::to_string(m_themeIndex + 1) + "/"
            + std::to_string(m_themes.size()) + ": "
            + m_themes[m_themeIndex].name);
    }
}

void EngineSimApplication::selectLayoutByIndex(int index) {
    const int total = LayoutCount + (int)m_customLayouts.size();
    if (index < 0 || index >= total) return;

    m_layoutIndex = index;
    m_savedLayoutName = getLayoutName(m_layoutIndex);
    m_settingsDirty = true;

    // Picking a card on the STYLE screen returns to the dash (v1.7.1).
    m_screen = 0;

    if (m_infoCluster != nullptr) {
        m_infoCluster->setLogMessage(std::string("LAYOUT ")
            + std::to_string(m_layoutIndex + 1) + "/"
            + std::to_string(total) + ": " + m_savedLayoutName
            + (m_layoutIndex >= LayoutCount ? " (CUSTOM)" : ""));
    }
}

std::string EngineSimApplication::getLayoutName(int index) const {
    if (index < 0) return "";
    if (index < LayoutCount) return LayoutPresets[index].name;

    const int custom = index - LayoutCount;
    if (custom < (int)m_customLayouts.size()) return m_customLayouts[custom].name;
    return "";
}

int EngineSimApplication::getLayoutCount() const {
    return LayoutCount + (int)m_customLayouts.size();
}

void EngineSimApplication::getLayoutPreviewRects(
    int index, std::vector<PreviewRect> *out) const
{
    if (out == nullptr) return;
    out->clear();

    // Start from the layout's preset (custom layouts build on the Default
    // preset) and collect the cluster rects. Sub-element overrides are not
    // part of the schematic preview.
    const int base = (index < LayoutCount) ? index : 0;
    const int clusterCount = (int)DashElement::InfoCluster + 1;
    float rects[clusterCount][4];
    bool visible[clusterCount];
    for (int e = 0; e <= (int)DashElement::InfoCluster; ++e) {
        visible[e] = false;
        rects[e][0] = rects[e][1] = rects[e][2] = rects[e][3] = 0.0f;
    }

    const LayoutPreset &preset = LayoutPresets[base];
    for (int i = 0; i < preset.count; ++i) {
        const LayoutRect &r = preset.rects[i];
        if (r.element < 0 || r.element > (int)DashElement::InfoCluster) continue;
        visible[r.element] = true;
        rects[r.element][0] = r.x0;
        rects[r.element][1] = r.y0;
        rects[r.element][2] = r.x1;
        rects[r.element][3] = r.y1;
    }

    if (index >= LayoutCount) {
        const int custom = index - LayoutCount;
        if (custom >= (int)m_customLayouts.size()) return;

        for (const LayoutOverride &o : m_customLayouts[custom].overrides) {
            if (o.element < 0 || o.element > (int)DashElement::InfoCluster) continue;

            if (o.hasRect) {
                visible[o.element] = true;
                rects[o.element][0] = o.x;
                rects[o.element][1] = o.y;
                rects[o.element][2] = o.x + o.w;
                rects[o.element][3] = o.y + o.h;
            }
            else {
                visible[o.element] = !o.hidden;
            }
        }
    }

    for (int e = 0; e <= (int)DashElement::InfoCluster; ++e) {
        if (!visible[e]) continue;
        PreviewRect p;
        p.x0 = rects[e][0]; p.y0 = rects[e][1];
        p.x1 = rects[e][2]; p.y1 = rects[e][3];
        out->push_back(p);
    }
}

ysTexture *EngineSimApplication::getLayoutThumbnail(int index) {
    if (index < LayoutCount) return nullptr;

    const int custom = index - LayoutCount;
    if (custom < 0 || custom >= (int)m_customLayouts.size()) return nullptr;

    CustomLayout &layout = m_customLayouts[custom];
    if (layout.thumb != nullptr) return layout.thumb;
    if (layout.thumbFile.empty()) return nullptr;

    const std::string path = m_assetPath + "/layouts/" + layout.thumbFile;
    ysTexture *texture = nullptr;
    if (m_engine.GetDevice()->CreateTexture(&texture, path.c_str()) == ysError::None) {
        layout.thumb = texture;
        return texture;
    }

    // Remember the failure so the file is not retried every frame.
    layout.thumbFile.clear();
    return nullptr;
}

void EngineSimApplication::destroyLayoutThumbnails() {
    for (CustomLayout &layout : m_customLayouts) {
        if (layout.thumb != nullptr) {
            m_engine.GetDevice()->DestroyTexture(layout.thumb);
            layout.thumb = nullptr;
        }
    }
}

void EngineSimApplication::openStyleScreen() {
    refreshStyleLists();
    m_screen = 4;
}

void EngineSimApplication::openDemoScreen() {
    // Career mode has no demo browser (your car is the career script).
    if (m_gameMode == GameMode::Career) return;
    scanDemos();
    m_screen = 5;
}

void EngineSimApplication::refreshStyleLists() {
    // Themes: recompiled only when the theme folder changed (hot reload).
    scanThemes();
    if (m_themeIndex < 0 || m_themeIndex >= (int)m_themes.size()) {
        // Work out which theme the current colours belong to.
        m_themeIndex = matchThemeByColors();
    }

    // Layouts: re-read every time (cheap) so new .layout/.png files show up.
    scanLayouts();

    // Re-resolve the current layout by name (custom files may have been
    // added or removed since the last scan).
    if (!m_savedLayoutName.empty()) {
        for (int i = 0; i < (int)m_customLayouts.size(); ++i) {
            if (m_customLayouts[i].name == m_savedLayoutName) {
                m_layoutIndex = LayoutCount + i;
                break;
            }
        }
    }
    if (m_layoutIndex >= LayoutCount + (int)m_customLayouts.size()) {
        m_layoutIndex = 0;
    }

    scanDemos();
}

void EngineSimApplication::scanDemos() {
    namespace fs = std::filesystem;
    m_demos.clear();

    std::error_code ec;
    const fs::path demoDir = fs::path(m_assetPath) / "engines" / "turbo-mod-demos";

    std::vector<fs::path> files;
    for (fs::directory_iterator it(demoDir, ec), end;
        !ec && it != end;
        it.increment(ec))
    {
        if (it->path().extension() == ".mr") files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());

    for (const fs::path &file : files) {
        DemoEntry entry;
        entry.file = file.filename().string();
        entry.name = file.stem().string();

        std::error_code pathEc;
        const fs::path canonical = fs::weakly_canonical(file, pathEc);
        entry.path = pathEc ? file.generic_string() : canonical.generic_string();

        // Display name: the engine's `name: "..."` in the script.
        std::ifstream in(file);
        std::string line;
        while (std::getline(in, line)) {
            const size_t pos = line.find("name:");
            if (pos == std::string::npos) continue;

            const size_t q0 = line.find('"', pos);
            if (q0 == std::string::npos) continue;

            const size_t q1 = line.find('"', q0 + 1);
            if (q1 == std::string::npos) continue;

            entry.name = line.substr(q0 + 1, q1 - q0 - 1);
            break;
        }

        m_demos.push_back(entry);
    }
}

bool EngineSimApplication::loadDemoByIndex(int index) {
    if (m_gameMode == GameMode::Career) return false;

    scanDemos();
    if (index < 0 || index >= (int)m_demos.size()) return false;

    const std::string path = m_demos[index].path;
    const std::string name = m_demos[index].name;
    const int count = (int)m_demos.size();

    if (loadEngineScriptFile(path)) {
        if (m_infoCluster != nullptr) {
            m_infoCluster->setLogMessage("DEMO " + std::to_string(index + 1) + "/"
                + std::to_string(count) + ": " + name);
        }
        m_screen = 0;
        return true;
    }

    if (m_infoCluster != nullptr) {
        m_infoCluster->setLogMessage("FAILED TO LOAD DEMO: " + name);
    }
    return false;
}

void EngineSimApplication::scanLayouts() {
    namespace fs = std::filesystem;
    destroyLayoutThumbnails();
    m_customLayouts.clear();
    m_customLayoutsScanned = true;

    std::error_code ec;
    const fs::path layoutDir = fs::path(m_assetPath) / "layouts";

    std::vector<fs::path> files;
    for (fs::directory_iterator it(layoutDir, ec), end;
        !ec && it != end;
        it.increment(ec))
    {
        if (it->path().extension() == ".layout") files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());

    for (const fs::path &file : files) {
        CustomLayout layout;
        layout.name = NameFromStem(file.stem().string());
        layout.file = file.filename().string();

        // PNG preview thumbnail: <stem>.png next to the .layout (shown on the
        // STYLE screen instead of the schematic).
        {
            std::error_code thumbEc;
            const fs::path thumbPath =
                file.parent_path() / (file.stem().string() + ".png");
            if (fs::is_regular_file(thumbPath, thumbEc)) {
                layout.thumbFile = thumbPath.filename().string();
            }
        }

        std::ifstream in(file);
        if (!in.is_open()) continue;

        std::string line;
        while (std::getline(in, line)) {
            const size_t hash = line.find('#');
            if (hash != std::string::npos) line = line.substr(0, hash);

            std::istringstream ss(line);
            std::string token;
            if (!(ss >> token)) continue;

            if (token == "element") {
                std::string id;
                float x, y, w, h;
                if (!(ss >> id >> x >> y >> w >> h)) continue;

                const int el = FindDashElementId(id);
                if (el < 0) continue;

                LayoutOverride o;
                o.element = el;
                o.hasRect = true;
                o.x = x; o.y = y; o.w = w; o.h = h;
                layout.overrides.push_back(o);
            }
            else if (token == "hide" || token == "show") {
                std::string id;
                if (!(ss >> id)) continue;

                const int el = FindDashElementId(id);
                if (el < 0) continue;

                LayoutOverride o;
                o.element = el;
                o.hidden = (token == "hide");
                layout.overrides.push_back(o);
            }
            else if (token == "color") {
                // color <id> 0xRRGGBB: per-element accent colour (v1.7.0).
                std::string id, value;
                if (!(ss >> id >> value)) continue;

                const int el = FindDashElementId(id);
                if (el < 0) continue;

                const unsigned long rgb = std::strtoul(value.c_str(), nullptr, 16);
                LayoutOverride o;
                o.element = el;
                o.hasAccent = true;
                o.accent = (int)(rgb & 0xFFFFFF);
                layout.overrides.push_back(o);
            }
        }

        m_customLayouts.push_back(layout);
    }
}

bool EngineSimApplication::resolveDashElement(DashElement id, Bounds *bounds) const {
    const DashElementOverride &o = m_elementOverrides[(int)id];
    if (o.hidden) return false;

    if (o.hasRect && m_hasWindowBounds) {
        *bounds = m_windowBounds
            .horizontalSplit(o.x, o.x + o.w)
            .verticalSplit(o.y, o.y + o.h);
    }
    return true;
}

bool EngineSimApplication::getDashAccent(DashElement id, ysVector *color) const {
    const DashElementOverride &o = m_elementOverrides[(int)id];
    if (!o.hasAccent) return false;

    if (color != nullptr) *color = o.accentColor;
    return true;
}

ysVector EngineSimApplication::resolveDashColor(DashElement id) const {
    const DashElementOverride &o = m_elementOverrides[(int)id];
    return o.hasAccent ? o.accentColor : m_foreground;
}

void EngineSimApplication::applyDashAccent(DashElement id, UiElement *element) const {
    if (element == nullptr) return;

    const DashElementOverride &o = m_elementOverrides[(int)id];
    if (o.hasAccent) element->setAccentOverride(true, o.accentColor);
    else element->setAccentOverride(false, ysVector());
}

void EngineSimApplication::drawUiImage(
    ysTexture *texture,
    float x0, float y0, float x1, float y1,
    float alpha)
{
    m_imageRenderer.draw(texture, x0, y0, x1, y1, alpha);
}

void EngineSimApplication::cycleDemoEngine(int direction) {
    // Career mode: your car is the career script, not the demo folder.
    if (m_gameMode == GameMode::Career) return;

    namespace fs = std::filesystem;
    std::error_code ec;

    std::vector<fs::path> demos;
    const fs::path demoDir("../assets/engines/turbo-mod-demos");
    for (fs::directory_iterator it(demoDir, ec), end;
        !ec && it != end;
        it.increment(ec))
    {
        if (it->path().extension() == ".mr") demos.push_back(it->path());
    }
    std::sort(demos.begin(), demos.end());

    if (demos.empty()) {
        if (m_infoCluster != nullptr) {
            m_infoCluster->setLogMessage("NO DEMO ENGINES FOUND");
        }
        return;
    }

    // Which demo is loaded right now?
    int current = -1;
    const fs::path loaded = fs::weakly_canonical(fs::path(m_loadedEngineScript), ec);
    for (int i = 0; i < (int)demos.size(); ++i) {
        ec.clear();
        const fs::path demo = fs::weakly_canonical(demos[i], ec);
        if (!ec && demo == loaded) { current = i; break; }
    }

    const int count = (int)demos.size();
    const int next = (current < 0)
        ? ((direction >= 0) ? 0 : count - 1)
        : (((current + direction) % count) + count) % count;

    if (loadEngineScriptFile(demos[next].generic_string())) {
        if (m_infoCluster != nullptr) {
            m_infoCluster->setLogMessage("DEMO " + std::to_string(next + 1) + "/"
                + std::to_string(count) + ": " + demos[next].stem().string());
        }
    }
    else if (m_infoCluster != nullptr) {
        m_infoCluster->setLogMessage("FAILED TO LOAD DEMO: "
            + demos[next].filename().string());
    }
}

// -----------------------------------------------------------------------------
// Drag strip timer, test driver & acceleration report (v1.5.0)
// -----------------------------------------------------------------------------

// v1.8.0: test driver target distance (m): 1/4 mile, 1/2 mile or 1 mile.
double EngineSimApplication::getDriverDistanceMeters() const {
    switch (m_driverDistance) {
        case 1: return 804.672;   // 1/2 mile
        case 2: return 1609.344;  // standing mile
        default: return 402.336;  // 1/4 mile
    }
}

// v1.8.0: the test driver's rolling launch restarts the drag strip timer at
// the moment the throttle goes down. A rolling run is not eligible for
// personal bests (they are standing-start times).
void EngineSimApplication::restartDragRun(bool rolling) {
    m_dragRunActive = true;
    m_dragQuarterDone = false;
    m_dragHalfDone = false;
    m_dragMileDone = false;
    m_dragRunRolling = rolling;
    m_dragRunTime = 0.0;
    m_dragStartDistance = (m_vehicle != nullptr)
        ? m_vehicle->getTravelledDistance() : 0.0;
    m_dragTime60 = -1.0;
    m_dragTime100 = -1.0;
    m_dragTime300 = -1.0;
    m_dragTimeQuarter = -1.0;
    m_dragTimeHalf = -1.0;
    m_dragTimeMile = -1.0;
    m_dragTrapSpeed = 0.0;
    m_dragTrapHalf = 0.0;
    m_dragTrapMile = 0.0;
}

void EngineSimApplication::updateDragTimer(double dt) {
    if (m_vehicle == nullptr || m_iceEngine == nullptr) return;
    if (m_infoCluster == nullptr) return;

    m_timerClock += dt;

    const double speed = m_vehicle->getSpeed();          // m/s
    const double speedKmh = speed * 3.6;
    const double speedMph = speedKmh / 1.609344;

    // v1.7.0: 60-0 mph braking test (runs independently of the drag run).
    updateBrakingTest(dt, speedMph);

    // v1.8.0: while the test driver creeps up to its rolling launch speed the
    // drag timer is not running - the rolling launch restarts it.
    if (m_testDriver && m_testDriverState == 4) {
        m_dragRunActive = false;
        return;
    }

    if (!m_dragRunActive) {
        // A run starts when the car pulls away from rest.
        if (speed > 0.3) {
            m_dragRunActive = true;
            m_dragQuarterDone = false;
            m_dragHalfDone = false;
            m_dragMileDone = false;
            m_dragRunRolling = false;
            m_dragRunTime = 0.0;
            m_dragStartDistance = m_vehicle->getTravelledDistance();
            m_dragTime60 = -1.0;
            m_dragTime100 = -1.0;
            m_dragTime300 = -1.0;
            m_dragTimeQuarter = -1.0;
            m_dragTimeHalf = -1.0;
            m_dragTimeMile = -1.0;
            m_dragTrapSpeed = 0.0;
            m_dragTrapHalf = 0.0;
            m_dragTrapMile = 0.0;
        }
        return;
    }

    m_dragRunTime += dt;
    const double distance =
        m_vehicle->getTravelledDistance() - m_dragStartDistance;

    char buffer[160];
    if (m_dragTime60 < 0.0 && speedMph >= 60.0) {
        m_dragTime60 = m_dragRunTime;

        // Personal-best ghost (v1.7.0): compare against the best 0-60.
        // Rolling runs (v1.8.0) are not eligible for a PB.
        if (m_dragRunRolling) {
            snprintf(buffer, sizeof(buffer),
                "0-60 MPH: %.2f S  (ROLLING)", m_dragTime60);
        }
        else if (m_pbZeroSixty > 0.0) {
            const double delta = m_dragTime60 - m_pbZeroSixty;
            if (delta < 0.0) {
                snprintf(buffer, sizeof(buffer),
                    "0-60 MPH: %.2f S  NEW PB (%+.2f)", m_dragTime60, delta);
                m_pbZeroSixty = m_dragTime60;
                savePersonalBests();
            }
            else {
                snprintf(buffer, sizeof(buffer),
                    "0-60 MPH: %.2f S  (PB %.2f, %+.2f)",
                    m_dragTime60, m_pbZeroSixty, delta);
            }
        }
        else {
            m_pbZeroSixty = m_dragTime60;
            savePersonalBests();
            snprintf(buffer, sizeof(buffer), "0-60 MPH: %.2f S  (PB SET)",
                m_dragTime60);
        }
        m_infoCluster->setLogMessage(buffer);
    }
    if (m_dragTime100 < 0.0 && speedKmh >= 100.0) {
        m_dragTime100 = m_dragRunTime;
        snprintf(buffer, sizeof(buffer), "0-100 KM/H: %.2f S", m_dragTime100);
        m_infoCluster->setLogMessage(buffer);
    }
    if (m_dragTime300 < 0.0 && speedKmh >= 300.0) {
        m_dragTime300 = m_dragRunTime;

        if (m_dragRunRolling) {
            snprintf(buffer, sizeof(buffer),
                "0-300 KM/H: %.2f S  (ROLLING)", m_dragTime300);
        }
        else if (m_pbZero300 > 0.0) {
            const double delta = m_dragTime300 - m_pbZero300;
            if (delta < 0.0) {
                snprintf(buffer, sizeof(buffer),
                    "0-300 KM/H: %.2f S  NEW PB (%+.2f)", m_dragTime300, delta);
                m_pbZero300 = m_dragTime300;
                savePersonalBests();
            }
            else {
                snprintf(buffer, sizeof(buffer),
                    "0-300 KM/H: %.2f S  (PB %.2f, %+.2f)",
                    m_dragTime300, m_pbZero300, delta);
            }
        }
        else {
            m_pbZero300 = m_dragTime300;
            savePersonalBests();
            snprintf(buffer, sizeof(buffer), "0-300 KM/H: %.2f S  (PB SET)",
                m_dragTime300);
        }
        m_infoCluster->setLogMessage(buffer);
    }
    if (!m_dragQuarterDone && distance >= 402.336) {
        m_dragQuarterDone = true;
        m_dragTimeQuarter = m_dragRunTime;
        m_dragTrapSpeed = speedKmh;

        // Personal-best ghost: compare the ET against the best run.
        // Rolling runs (v1.8.0) are not eligible for a PB.
        if (m_dragRunRolling) {
            snprintf(buffer, sizeof(buffer),
                "1/4 MILE: %.2f S @ %.0f KM/H  (ROLLING)",
                m_dragTimeQuarter, m_dragTrapSpeed);
        }
        else if (m_pbQuarterTime > 0.0) {
            const double delta = m_dragTimeQuarter - m_pbQuarterTime;
            if (delta < 0.0) {
                snprintf(buffer, sizeof(buffer),
                    "1/4 MILE: %.2f S @ %.0f KM/H  NEW PB (%+.2f S)",
                    m_dragTimeQuarter, m_dragTrapSpeed, delta);
                m_pbQuarterTime = m_dragTimeQuarter;
                m_pbQuarterTrap = m_dragTrapSpeed;
                savePersonalBests();
            }
            else {
                snprintf(buffer, sizeof(buffer),
                    "1/4 MILE: %.2f S @ %.0f KM/H  (PB %.2f S, %+.2f)",
                    m_dragTimeQuarter, m_dragTrapSpeed, m_pbQuarterTime, delta);
            }
        }
        else {
            m_pbQuarterTime = m_dragTimeQuarter;
            m_pbQuarterTrap = m_dragTrapSpeed;
            savePersonalBests();
            snprintf(buffer, sizeof(buffer),
                "1/4 MILE: %.2f S @ %.0f KM/H  (PB SET)",
                m_dragTimeQuarter, m_dragTrapSpeed);
        }
        m_infoCluster->setLogMessage(buffer);
    }
    if (!m_dragHalfDone && distance >= 804.672) {
        m_dragHalfDone = true;
        m_dragTimeHalf = m_dragRunTime;
        m_dragTrapHalf = speedKmh;

        if (m_dragRunRolling) {
            snprintf(buffer, sizeof(buffer),
                "1/2 MILE: %.2f S @ %.0f KM/H  (ROLLING)",
                m_dragTimeHalf, m_dragTrapHalf);
        }
        else if (m_pbHalfTime > 0.0) {
            const double delta = m_dragTimeHalf - m_pbHalfTime;
            if (delta < 0.0) {
                snprintf(buffer, sizeof(buffer),
                    "1/2 MILE: %.2f S @ %.0f KM/H  NEW PB (%+.2f S)",
                    m_dragTimeHalf, m_dragTrapHalf, delta);
                m_pbHalfTime = m_dragTimeHalf;
                m_pbHalfTrap = m_dragTrapHalf;
                savePersonalBests();
            }
            else {
                snprintf(buffer, sizeof(buffer),
                    "1/2 MILE: %.2f S @ %.0f KM/H  (PB %.2f S, %+.2f)",
                    m_dragTimeHalf, m_dragTrapHalf, m_pbHalfTime, delta);
            }
        }
        else {
            m_pbHalfTime = m_dragTimeHalf;
            m_pbHalfTrap = m_dragTrapHalf;
            savePersonalBests();
            snprintf(buffer, sizeof(buffer),
                "1/2 MILE: %.2f S @ %.0f KM/H  (PB SET)",
                m_dragTimeHalf, m_dragTrapHalf);
        }
        m_infoCluster->setLogMessage(buffer);
    }
    if (!m_dragMileDone && distance >= 1609.344) {
        m_dragMileDone = true;
        m_dragTimeMile = m_dragRunTime;
        m_dragTrapMile = speedKmh;

        if (m_dragRunRolling) {
            snprintf(buffer, sizeof(buffer),
                "STANDING MILE: %.2f S @ %.0f KM/H  (ROLLING)",
                m_dragTimeMile, m_dragTrapMile);
        }
        else if (m_pbMileTime > 0.0) {
            const double delta = m_dragTimeMile - m_pbMileTime;
            if (delta < 0.0) {
                snprintf(buffer, sizeof(buffer),
                    "STANDING MILE: %.2f S @ %.0f KM/H  NEW PB (%+.2f S)",
                    m_dragTimeMile, m_dragTrapMile, delta);
                m_pbMileTime = m_dragTimeMile;
                m_pbMileTrap = m_dragTrapMile;
                savePersonalBests();
            }
            else {
                snprintf(buffer, sizeof(buffer),
                    "STANDING MILE: %.2f S @ %.0f KM/H  (PB %.2f S, %+.2f)",
                    m_dragTimeMile, m_dragTrapMile, m_pbMileTime, delta);
            }
        }
        else {
            m_pbMileTime = m_dragTimeMile;
            m_pbMileTrap = m_dragTrapMile;
            savePersonalBests();
            snprintf(buffer, sizeof(buffer),
                "STANDING MILE: %.2f S @ %.0f KM/H  (PB SET)",
                m_dragTimeMile, m_dragTrapMile);
        }
        m_infoCluster->setLogMessage(buffer);
    }

    // The run ends when the car comes back to a stop.
    if (speed < 0.2) {
        m_dragRunActive = false;
        if (m_dragTime60 > 0.0 || m_dragTime100 > 0.0 || m_dragTime300 > 0.0
            || m_dragQuarterDone || m_dragHalfDone || m_dragMileDone)
        {
            writeAccelReport();
        }
    }

    // v2.0.0: the PBs above can complete career events.
    careerCheckEvents();
}

void EngineSimApplication::updateBrakingTest(double dt, double speedMph) {
    // 60-0 mph braking test (v1.7.0): starts when the speed drops below
    // 60 mph after having been above it, ends at a standstill.
    if (!m_brakingActive) {
        if (speedMph >= 60.0) {
            m_brakeTestAbove60 = true;
        }
        else if (m_brakeTestAbove60 && speedMph < 59.5 && speedMph > 1.0) {
            m_brakeTestAbove60 = false;
            m_brakingActive = true;
            m_brakingStartDistance = m_vehicle->getTravelledDistance();
            m_brakingStartClock = m_timerClock;
        }
        return;
    }

    // Aborted: the car sped back up over 60 mph.
    if (speedMph >= 60.0) {
        m_brakingActive = false;
        m_brakeTestAbove60 = true;
        return;
    }

    if (speedMph < 0.5) {
        m_brakingActive = false;
        m_brakingDistance = m_vehicle->getTravelledDistance() - m_brakingStartDistance;
        m_brakingTime = m_timerClock - m_brakingStartClock;

        char buffer[128];
        if (m_pbBraking > 0.0) {
            const double delta = m_brakingDistance - m_pbBraking;
            if (delta < 0.0) {
                snprintf(buffer, sizeof(buffer),
                    "60-0 MPH: %.1f M (%.1f S)  NEW PB (%+.1f M)",
                    m_brakingDistance, m_brakingTime, delta);
                m_pbBraking = m_brakingDistance;
                savePersonalBests();
            }
            else {
                snprintf(buffer, sizeof(buffer),
                    "60-0 MPH: %.1f M (%.1f S)  (PB %.1f M, %+.1f)",
                    m_brakingDistance, m_brakingTime, m_pbBraking, delta);
            }
        }
        else {
            m_pbBraking = m_brakingDistance;
            savePersonalBests();
            snprintf(buffer, sizeof(buffer),
                "60-0 MPH: %.1f M (%.1f S)  (PB SET)",
                m_brakingDistance, m_brakingTime);
        }
        if (m_infoCluster != nullptr) {
            m_infoCluster->setLogMessage(buffer);
        }

        writeBrakingReport();
    }

    // v2.0.0: a short braking test can complete a career event.
    careerCheckEvents();
}

void EngineSimApplication::writeAccelReport() {
    if (m_iceEngine == nullptr) return;

    namespace fs = std::filesystem;
    std::error_code ec;

    const fs::path enginePath = fs::weakly_canonical(
        fs::path(getEngineScriptPath()), ec);
    if (ec || enginePath.empty()) return;

    const fs::path outPath = enginePath.parent_path()
        / (enginePath.stem().string() + "_accel.txt");

    std::ofstream out(outPath, std::ios::app);
    if (!out.is_open()) return;

    char timeBuffer[64] = "";
    const std::time_t now = std::time(nullptr);
    std::tm localTime = {};
#ifdef _MSC_VER
    localtime_s(&localTime, &now);
#else
    localTime = *std::localtime(&now);
#endif
    std::strftime(timeBuffer, sizeof(timeBuffer), "%Y-%m-%d %H:%M:%S",
        &localTime);

    out << "ES2D TURBO VERSION v" << s_buildVersion
        << " - ACCELERATION RUN\n";
    out << "Engine  : " << m_iceEngine->getName() << "\n";
    out << "Date    : " << timeBuffer << "\n";

    out << std::fixed << std::setprecision(2);
    if (m_dragTime60 > 0.0) {
        out << "0-60 mph   : " << m_dragTime60 << " s\n";
    }
    else {
        out << "0-60 mph   : n/a\n";
    }

    if (m_dragTime100 > 0.0) {
        out << "0-100 km/h : " << m_dragTime100 << " s\n";
    }
    else {
        out << "0-100 km/h : n/a\n";
    }

    if (m_dragTime300 > 0.0) {
        out << std::setprecision(2) << "0-300 km/h : " << m_dragTime300 << " s\n";
    }
    else {
        out << "0-300 km/h : n/a\n";
    }

    if (m_dragQuarterDone) {
        out << std::setprecision(2) << "1/4 mile   : " << m_dragTimeQuarter << " s @ "
            << std::setprecision(1) << m_dragTrapSpeed << " km/h\n";
    }
    else {
        out << "1/4 mile   : n/a\n";
    }
    if (m_dragHalfDone) {
        out << std::setprecision(2) << "1/2 mile   : " << m_dragTimeHalf << " s @ "
            << std::setprecision(1) << m_dragTrapHalf << " km/h\n";
    }
    else {
        out << "1/2 mile   : n/a\n";
    }
    if (m_dragMileDone) {
        out << std::setprecision(2) << "1 mile     : " << m_dragTimeMile << " s @ "
            << std::setprecision(1) << m_dragTrapMile << " km/h\n";
    }
    else {
        out << "1 mile     : n/a\n";
    }

    // v1.7.0: personal bests (drag ghost) at the bottom of the report.
    out << "\n";
    if (m_pbZeroSixty > 0.0) out << std::setprecision(2) << "PB 0-60 mph : " << m_pbZeroSixty << " s\n";
    if (m_pbZero300 > 0.0) out << std::setprecision(2) << "PB 0-300 km/h : " << m_pbZero300 << " s\n";
    if (m_pbQuarterTime > 0.0) {
        out << std::setprecision(2) << "PB 1/4 mile : " << m_pbQuarterTime << " s @ "
            << std::setprecision(1) << m_pbQuarterTrap << " km/h\n";
    }
    if (m_pbHalfTime > 0.0) {
        out << std::setprecision(2) << "PB 1/2 mile : " << m_pbHalfTime << " s @ "
            << std::setprecision(1) << m_pbHalfTrap << " km/h\n";
    }
    if (m_pbMileTime > 0.0) {
        out << std::setprecision(2) << "PB 1 mile   : " << m_pbMileTime << " s @ "
            << std::setprecision(1) << m_pbMileTrap << " km/h\n";
    }
    if (m_pbBraking > 0.0) {
        out << "PB 60-0 mph : " << std::setprecision(1) << m_pbBraking << " m\n";
    }
    out << "\n";
}

// v1.7.0: 60-0 mph braking test result, appended to the same accel report.
void EngineSimApplication::writeBrakingReport() {
    if (m_iceEngine == nullptr) return;

    namespace fs = std::filesystem;
    std::error_code ec;

    const fs::path enginePath = fs::weakly_canonical(
        fs::path(getEngineScriptPath()), ec);
    if (ec || enginePath.empty()) return;

    const fs::path outPath = enginePath.parent_path()
        / (enginePath.stem().string() + "_accel.txt");

    std::ofstream out(outPath, std::ios::app);
    if (!out.is_open()) return;

    char timeBuffer[64] = "";
    const std::time_t now = std::time(nullptr);
    std::tm localTime = {};
#ifdef _MSC_VER
    localtime_s(&localTime, &now);
#else
    localTime = *std::localtime(&now);
#endif
    std::strftime(timeBuffer, sizeof(timeBuffer), "%Y-%m-%d %H:%M:%S",
        &localTime);

    out << "ES2D TURBO VERSION v" << s_buildVersion
        << " - BRAKING TEST\n";
    out << "Engine  : " << m_iceEngine->getName() << "\n";
    out << "Date    : " << timeBuffer << "\n";
    out << std::fixed << std::setprecision(1);
    out << "60-0 mph  : " << m_brakingDistance << " m";
    out << std::setprecision(2);
    out << " (" << m_brakingTime << " s)\n";
    if (m_pbBraking > 0.0) {
        out << std::setprecision(1);
        out << "PB 60-0   : " << m_pbBraking << " m\n";
    }
    out << "\n";
}

// --- v1.7.0: personal bests file (<engine>_pb.txt) ---------------------------
// Plain key=value lines saved next to the engine script:
//   quarter_time=12.345   quarter_trap_kmh=185.2
//   zero_to_sixty=4.21    braking_60_0_m=34.5

bool EngineSimApplication::loadPersonalBests() {
    m_pbQuarterTime = -1.0;
    m_pbQuarterTrap = -1.0;
    m_pbHalfTime = -1.0;
    m_pbHalfTrap = -1.0;
    m_pbMileTime = -1.0;
    m_pbMileTrap = -1.0;
    m_pbZero300 = -1.0;
    m_pbZeroSixty = -1.0;
    m_pbBraking = -1.0;

    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path enginePath = fs::weakly_canonical(
        fs::path(getEngineScriptPath()), ec);
    if (ec || enginePath.empty()) return false;

    const fs::path pbPath = enginePath.parent_path()
        / (enginePath.stem().string() + "_pb.txt");

    std::ifstream in(pbPath);
    if (!in.is_open()) return false;

    std::string line;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;

        const std::string key = line.substr(0, eq);
        const double value = std::atof(line.c_str() + eq + 1);

        if (key == "quarter_time") m_pbQuarterTime = value;
        else if (key == "quarter_trap_kmh") m_pbQuarterTrap = value;
        else if (key == "half_time") m_pbHalfTime = value;
        else if (key == "half_trap_kmh") m_pbHalfTrap = value;
        else if (key == "mile_time") m_pbMileTime = value;
        else if (key == "mile_trap_kmh") m_pbMileTrap = value;
        else if (key == "zero_to_300") m_pbZero300 = value;
        else if (key == "zero_to_sixty") m_pbZeroSixty = value;
        else if (key == "braking_60_0_m") m_pbBraking = value;
    }

    return true;
}

void EngineSimApplication::savePersonalBests() {
    if (m_pbQuarterTime <= 0.0 && m_pbZeroSixty <= 0.0 && m_pbBraking <= 0.0
        && m_pbHalfTime <= 0.0 && m_pbMileTime <= 0.0 && m_pbZero300 <= 0.0)
    {
        return;
    }

    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path enginePath = fs::weakly_canonical(
        fs::path(getEngineScriptPath()), ec);
    if (ec || enginePath.empty()) return;

    const fs::path pbPath = enginePath.parent_path()
        / (enginePath.stem().string() + "_pb.txt");

    std::ofstream out(pbPath, std::ios::out);
    if (!out.is_open()) return;

    out << "# ES2D Turbo Version personal bests - written by the game\n";
    out << std::fixed << std::setprecision(3);
    if (m_pbZeroSixty > 0.0) out << "zero_to_sixty=" << m_pbZeroSixty << "\n";
    if (m_pbZero300 > 0.0) out << "zero_to_300=" << m_pbZero300 << "\n";
    if (m_pbQuarterTime > 0.0) {
        out << "quarter_time=" << m_pbQuarterTime << "\n";
        out << std::setprecision(2) << "quarter_trap_kmh=" << m_pbQuarterTrap << "\n";
        out << std::setprecision(3);
    }
    if (m_pbHalfTime > 0.0) {
        out << "half_time=" << m_pbHalfTime << "\n";
        out << std::setprecision(2) << "half_trap_kmh=" << m_pbHalfTrap << "\n";
        out << std::setprecision(3);
    }
    if (m_pbMileTime > 0.0) {
        out << "mile_time=" << m_pbMileTime << "\n";
        out << std::setprecision(2) << "mile_trap_kmh=" << m_pbMileTrap << "\n";
        out << std::setprecision(3);
    }
    if (m_pbBraking > 0.0) {
        out << std::setprecision(2) << "braking_60_0_m=" << m_pbBraking << "\n";
    }
}

void EngineSimApplication::updateTestDriver(double dt) {
    if (!m_testDriver || m_iceEngine == nullptr || m_simulator == nullptr
        || m_vehicle == nullptr)
    {
        return;
    }

    Transmission *transmission = m_simulator->getTransmission();
    if (transmission == nullptr) return;

    const double speed = m_vehicle->getSpeed();
    const double rpm = m_iceEngine->getRpm();
    const double redline = units::toRpm(m_iceEngine->getRedline());

    // v1.8.0 test driver tuning: launch rpm ([C] + wheel), target distance
    // ([B] + wheel) and the rolling start ([N] + wheel). 0 = auto.
    const double launchTarget = (m_driverLaunchRpm > 0.0)
        ? std::fmin(redline * 0.95, m_driverLaunchRpm)
        : redline * 0.55;
    const double distanceTarget = getDriverDistanceMeters();

    m_testDriverTimer += dt;

    auto abort = [this](const char *message) {
        m_testDriver = false;
        m_autoShift = m_testDriverPrevAutoShift;
        m_driverThrottle = 0.0;
        m_driverClutch = 1.0;
        m_driverBrake = 0.0;
        m_driverStarter = false;
        m_testDriverState = 0;
        // v2.2.0: an aborted run cancels the career mission it was running.
        if (m_careerMission >= 0) {
            if (CareerEvents[m_careerMission].type != 0) {
                m_driverDistance = m_careerMissionPrevDistance;
                m_driverRollingKmh = m_careerMissionPrevRolling;
            }
            m_careerMission = -1;
        }
        if (m_infoCluster != nullptr) m_infoCluster->setLogMessage(message);
    };

    switch (m_testDriverState) {
        case 0: // waiting for the car to be at rest
            m_driverBrake = 0.0;
            m_driverThrottle = 0.0;
            m_driverClutch = 1.0;
            m_driverStarter = false;

            if (speed < 0.3) {
                // Get ready: ignition on, 1st gear (cranking the engine if it
                // is not running).
                m_iceEngine->getIgnitionModule()->m_enabled = true;
                if (transmission->getGear() != 0) transmission->changeGear(0);
                m_testDriverTimer = 0.0;

                if (m_driverRollingKmh > 0.0) {
                    // Rolling start (v1.8.0): creep up to the rolling speed with
                    // the clutch engaged, then floor it.
                    m_driverThrottle = 0.25;
                    m_driverClutch = 1.0;
                    m_driverStarter = true;
                    m_testDriverState = 4;
                    m_infoCluster->setLogMessage(
                        "TEST DRIVER: ROLLING TO LAUNCH SPEED");
                }
                else {
                    // Standing start: clutch out, WOT to build launch revs.
                    m_driverThrottle = 1.0;
                    m_driverClutch = 0.0;
                    m_driverStarter = true;
                    m_testDriverState = 1;
                    m_infoCluster->setLogMessage("TEST DRIVER: STAGING");
                }
            }
            break;

        case 1: { // staging: build the launch revs with the clutch out
            m_driverThrottle = 1.0;
            m_driverClutch = 0.0;
            m_driverBrake = 0.0;
            m_driverStarter = (rpm < 400.0);

            if (rpm >= launchTarget) {
                // Dump the clutch.
                m_driverClutch = 1.0;
                m_driverStarter = false;
                m_testDriverTimer = 0.0;
                m_testDriverStartDistance = m_vehicle->getTravelledDistance();
                m_testDriverState = 2;
                m_infoCluster->setLogMessage("TEST DRIVER: LAUNCH");
            }
            else if (m_testDriverTimer > 8.0) {
                abort("TEST DRIVER: ABORTED (ENGINE DID NOT START)");
            }
            break;
        }

        case 4: { // rolling to the launch speed (rolling start)
            m_driverThrottle = 0.25;
            m_driverClutch = 1.0;
            m_driverBrake = 0.0;
            m_driverStarter = (rpm < 400.0);

            const double rollingSpeed = m_driverRollingKmh / 3.6;
            if (speed >= rollingSpeed) {
                // Launch: floor it and restart the drag strip timer (rolling
                // runs are logged but do not count for personal bests).
                m_driverThrottle = 1.0;
                m_driverStarter = false;
                m_testDriverTimer = 0.0;
                m_testDriverStartDistance = m_vehicle->getTravelledDistance();
                restartDragRun(true);
                m_testDriverState = 2;
                m_infoCluster->setLogMessage("TEST DRIVER: ROLLING LAUNCH");
            }
            else if (m_testDriverTimer > 30.0) {
                abort("TEST DRIVER: ABORTED (ROLLING SPEED NOT REACHED)");
            }
            break;
        }

        case 2: // the run: WOT, clutch in, auto-shift does the gears
            m_driverThrottle = 1.0;
            m_driverClutch = 1.0;
            m_driverBrake = 0.0;
            m_driverStarter = false;

            if (m_vehicle->getTravelledDistance() - m_testDriverStartDistance
                    >= distanceTarget
                || m_testDriverTimer > 120.0)
            {
                // Target distance done (or too slow): brake to a stop.
                m_driverThrottle = 0.0;
                m_driverBrake = 1.0;
                m_testDriverTimer = 0.0;
                m_testDriverState = 3;
            }
            break;

        case 3: // braking to a stop
            m_driverThrottle = 0.0;
            m_driverClutch = 0.0;
            m_driverBrake = 1.0;
            m_driverStarter = false;

            if (speed < 0.2) {
                // v2.2.0: settle first so the braking test and the PB checks
                // can finish before the career mission result is evaluated.
                m_testDriverTimer = 0.0;
                m_testDriverState = 6;
            }
            break;

        case 6: // v2.2.0: settle after the stop, then report the mission
            m_driverThrottle = 0.0;
            m_driverClutch = 0.0;
            m_driverBrake = 1.0;
            m_driverStarter = false;

            if (m_testDriverTimer > 0.75) {
                m_driverBrake = 0.0;
                m_driverClutch = 1.0;
                m_testDriver = false;
                m_autoShift = m_testDriverPrevAutoShift;
                m_testDriverState = 0;
                m_infoCluster->setLogMessage("TEST DRIVER: RUN COMPLETE");
                careerMissionFinished();
            }
            break;

        case 5: { // v2.2.0: dyno pull mission - start the engine first
            m_driverBrake = 0.0;
            m_driverClutch = 0.0;
            m_driverThrottle = 0.0;
            m_driverStarter = (rpm < 400.0);
            if (m_iceEngine->getIgnitionModule() != nullptr) {
                m_iceEngine->getIgnitionModule()->m_enabled = true;
            }

            if (rpm > 550.0 || m_testDriverTimer > 6.0) {
                m_simulator->m_dyno.m_enabled = true;
                startDynoRun();
                if (m_oscCluster != nullptr) m_oscCluster->focusDynoScopes();
                m_driverStarter = false;
                m_testDriverTimer = 0.0;
                m_testDriverState = 7;
                m_infoCluster->setLogMessage("TEST DRIVER: DYNO PULL");
            }
            break;
        }

        case 7: // v2.2.0: the dyno sweep - full throttle until the pull reaches the
                // redline (the main loop finishes the run and disables the dyno).
            m_driverThrottle = 1.0;
            m_driverClutch = 0.0;
            m_driverBrake = 0.0;
            m_driverStarter = false;

            if (!m_simulator->m_dyno.m_enabled) {
                m_driverThrottle = 0.0;
                m_driverClutch = 1.0;
                m_testDriver = false;
                m_autoShift = m_testDriverPrevAutoShift;
                m_testDriverState = 0;
                m_infoCluster->setLogMessage("TEST DRIVER: DYNO RUN COMPLETE");
                careerMissionFinished();
            }
            else if (m_testDriverTimer > 90.0) {
                m_simulator->m_dyno.m_enabled = false;
                cancelDynoRun();
                abort("TEST DRIVER: ABORTED (DYNO TIMEOUT)");
            }
            break;

        default:
            m_testDriverState = 0;
            break;
    }
}

void EngineSimApplication::drawGenerated(
    const GeometryGenerator::GeometryIndices &indices,
    int layer)
{
    drawGenerated(indices, layer, m_shaders.GetRegularFlags());
}

void EngineSimApplication::drawGeneratedUi(
    const GeometryGenerator::GeometryIndices &indices,
    int layer)
{
    drawGenerated(indices, layer, m_shaders.GetUiFlags());
}

void EngineSimApplication::drawGenerated(
    const GeometryGenerator::GeometryIndices &indices,
    int layer,
    dbasic::StageEnableFlags flags)
{
    m_engine.DrawGeneric(
        flags,
        m_geometryIndexBuffer,
        m_geometryVertexBuffer,
        sizeof(dbasic::Vertex),
        indices.BaseIndex,
        indices.BaseVertex,
        indices.FaceCount,
        false,
        layer);
}

void EngineSimApplication::configure(const ApplicationSettings &settings) {
    m_applicationSettings = settings;

    if (settings.startFullscreen) {
        m_engine.GetGameWindow()->SetWindowStyle(ysWindow::WindowStyle::Fullscreen);
    }

    m_background = ysColor::srgbiToLinear(m_applicationSettings.colorBackground);
    m_foreground = ysColor::srgbiToLinear(m_applicationSettings.colorForeground);
    m_shadow = ysColor::srgbiToLinear(m_applicationSettings.colorShadow);
    m_highlight1 = ysColor::srgbiToLinear(m_applicationSettings.colorHighlight1);
    m_highlight2 = ysColor::srgbiToLinear(m_applicationSettings.colorHighlight2);
    m_pink = ysColor::srgbiToLinear(m_applicationSettings.colorPink);
    m_red = ysColor::srgbiToLinear(m_applicationSettings.colorRed);
    m_orange = ysColor::srgbiToLinear(m_applicationSettings.colorOrange);
    m_yellow = ysColor::srgbiToLinear(m_applicationSettings.colorYellow);
    m_blue = ysColor::srgbiToLinear(m_applicationSettings.colorBlue);
    m_green = ysColor::srgbiToLinear(m_applicationSettings.colorGreen);
}

void EngineSimApplication::createObjects(Engine *engine) {
    for (int i = 0; i < engine->getCylinderCount(); ++i) {
        ConnectingRodObject *rodObject = new ConnectingRodObject;
        rodObject->initialize(this);
        rodObject->m_connectingRod = engine->getConnectingRod(i);
        m_objects.push_back(rodObject);

        PistonObject *pistonObject = new PistonObject;
        pistonObject->initialize(this);
        pistonObject->m_piston = engine->getPiston(i);
        m_objects.push_back(pistonObject);

        CombustionChamberObject *ccObject = new CombustionChamberObject;
        ccObject->initialize(this);
        ccObject->m_chamber = m_iceEngine->getChamber(i);
        m_objects.push_back(ccObject);
    }

    for (int i = 0; i < engine->getCrankshaftCount(); ++i) {
        CrankshaftObject *crankshaftObject = new CrankshaftObject;
        crankshaftObject->initialize(this);
        crankshaftObject->m_crankshaft = engine->getCrankshaft(i);
        m_objects.push_back(crankshaftObject);
    }

    for (int i = 0; i < engine->getCylinderBankCount(); ++i) {
        CylinderBankObject *cbObject = new CylinderBankObject;
        cbObject->initialize(this);
        cbObject->m_bank = engine->getCylinderBank(i);
        cbObject->m_head = engine->getHead(i);
        m_objects.push_back(cbObject);

        CylinderHeadObject *chObject = new CylinderHeadObject;
        chObject->initialize(this);
        chObject->m_head = engine->getHead(i);
        chObject->m_engine = engine;
        m_objects.push_back(chObject);
    }

    int turboVisualIndex = 0;
    for (int i = 0; i < engine->getTurbochargerCount(); ++i) {
        Turbocharger *turbocharger = engine->getTurbocharger(i);
        if (turbocharger == nullptr || !turbocharger->isEnabled()) continue;

        TurbochargerObject *turboObject = new TurbochargerObject;
        turboObject->initialize(this);
        turboObject->m_turbocharger = turbocharger;
        turboObject->m_engine = engine;
        turboObject->m_index = turboVisualIndex++;
        m_objects.push_back(turboObject);
    }
}

void EngineSimApplication::destroyObjects() {
    for (SimulationObject *object : m_objects) {
        object->destroy();
        delete object;
    }

    m_objects.clear();
}

const SimulationObject::ViewParameters &
    EngineSimApplication::getViewParameters() const
{
    return m_viewParameters;
}

bool EngineSimApplication::loadScript() {
    Engine *engine = nullptr;
    Vehicle *vehicle = nullptr;
    Transmission *transmission = nullptr;

#ifdef ATG_ENGINE_SIM_PIRANHA_ENABLED
    es_script::Compiler compiler;
    compiler.initialize();
    const bool compiled = compiler.compile(m_currentScriptPath.c_str());
    if (compiled) {
        const es_script::Compiler::Output output = compiler.execute();
        configure(output.applicationSettings);

        // A theme picked in the game ([F4]) overrides the script's theme:
        // find it by name among the .mr themes in assets/themes. Without a
        // saved theme the script's colors are used as-is (cycleTheme()
        // works out where they sit in the list when [F4] is pressed).
        if (!m_savedThemeName.empty()) {
            scanThemes();
            bool found = false;
            for (int i = 0; i < (int)m_themes.size() && !found; ++i) {
                if (m_themes[i].name == m_savedThemeName) {
                    m_themeIndex = i;
                    applyThemeSettings(m_themes[i].settings);
                    found = true;
                }
            }
        }
        else {
            m_themeIndex = -1;
        }

        engine = output.engine;
        vehicle = output.vehicle;
        transmission = output.transmission;
    }

    compiler.destroy();
#endif /* ATG_ENGINE_SIM_PIRANHA_ENABLED */

    if (engine == nullptr) {
        return false;
    }

    if (vehicle == nullptr) {
        Vehicle::Parameters vehParams;
        vehParams.mass = units::mass(1597, units::kg);
        vehParams.diffRatio = 3.42;
        vehParams.tireRadius = units::distance(10, units::inch);
        vehParams.dragCoefficient = 0.25;
        vehParams.crossSectionArea = units::distance(6.0, units::foot) * units::distance(6.0, units::foot);
        vehParams.rollingResistance = 2000.0;
        vehicle = new Vehicle;
        vehicle->initialize(vehParams);
    }

    if (transmission == nullptr) {
        const double gearRatios[] = { 2.97, 2.07, 1.43, 1.00, 0.84, 0.56 };
        Transmission::Parameters tParams;
        tParams.GearCount = 6;
        tParams.GearRatios = gearRatios;
        tParams.MaxClutchTorque = units::torque(1000.0, units::ft_lb);
        transmission = new Transmission;
        transmission->initialize(tParams);
    }

    loadEngine(engine, vehicle, transmission);
    refreshUserInterface();

    return true;
}

void EngineSimApplication::requestEngineLoadDialog() {
    m_engineDialogRequested = true;
}

void EngineSimApplication::openEngineLoadDialog() {
#if defined(_WIN32)
    namespace fs = std::filesystem;

    std::error_code ec;
    const fs::path enginesDir = fs::absolute(fs::path(m_assetPath) / "engines", ec);
    const std::string initialDir = enginesDir.string();

    char filename[MAX_PATH] = { 0 };

    OPENFILENAMEA ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFilter = "Engine scripts (*.mr)\0*.mr\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrInitialDir = initialDir.c_str();
    ofn.lpstrTitle = "Load Engine";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn) != 0) {
        if (loadEngineScriptFile(filename)) {
            m_infoCluster->setLogMessage("LOADED ENGINE: " + m_iceEngine->getName());
        }
        else {
            m_infoCluster->setLogMessage("FAILED TO LOAD ENGINE (SEE error_log.log)");
        }
    }
#endif /* _WIN32 */
}

void EngineSimApplication::requestThemeImportDialog() {
    m_themeDialogRequested = true;
}

void EngineSimApplication::openThemeImportDialog() {
#if defined(_WIN32)
    namespace fs = std::filesystem;

    std::error_code ec;
    const fs::path themesDir = fs::absolute(fs::path(m_assetPath) / "themes", ec);
    const std::string initialDir = themesDir.string();

    char filename[MAX_PATH] = { 0 };

    OPENFILENAMEA ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFilter = "Theme scripts (*.mr)\0*.mr\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrInitialDir = initialDir.c_str();
    ofn.lpstrTitle = "Import Theme";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn) != 0) {
        if (importThemeFile(filename)) {
            m_infoCluster->setLogMessage("THEME: " + m_savedThemeName);
        }
        else {
            m_infoCluster->setLogMessage(
                "THEME FAILED TO LOAD (NEEDS A public node AND valid COLORS)");
        }
    }
#endif /* _WIN32 */
}

bool EngineSimApplication::importThemeFile(const std::string &themePath) {
    namespace fs = std::filesystem;

    std::error_code ec;
    const fs::path assetsRoot = fs::weakly_canonical(fs::path(m_assetPath), ec);
    if (ec) return false;

    const fs::path chosen = fs::weakly_canonical(fs::path(themePath), ec);
    if (ec) return false;

    if (!fs::is_regular_file(chosen, ec) || ec) return false;

    // Drop the file into assets/themes so it survives restarts and takes part
    // in the [F4] theme cycle.
    const fs::path themesDir = assetsRoot / "themes";
    fs::create_directories(themesDir, ec);

    const fs::path dest = themesDir / chosen.filename();
    if (chosen != dest) {
        fs::copy_file(chosen, dest, fs::copy_options::overwrite_existing, ec);
        if (ec) return false;
    }

    // Rescan the theme folder and select the theme that came from this file.
    m_themesScanned = false;
    scanThemes();

    const std::string name = NameFromStem(dest.stem().string());
    for (int i = 0; i < (int)m_themes.size(); ++i) {
        if (m_themes[i].name == name) {
            m_themeIndex = i;
            m_savedThemeName = name;
            applyThemeSettings(m_themes[i].settings);
            m_settingsDirty = true;
            refreshUserInterface();
            return true;
        }
    }
    return false;
}

void EngineSimApplication::requestLayoutImportDialog() {
    m_layoutDialogRequested = true;
}

void EngineSimApplication::openLayoutImportDialog() {
#if defined(_WIN32)
    namespace fs = std::filesystem;

    std::error_code ec;
    const fs::path layoutsDir = fs::absolute(fs::path(m_assetPath) / "layouts", ec);
    const std::string initialDir = layoutsDir.string();

    char filename[MAX_PATH] = { 0 };

    OPENFILENAMEA ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFilter = "Layout files (*.layout)\0*.layout\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrInitialDir = initialDir.c_str();
    ofn.lpstrTitle = "Import Layout";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn) != 0) {
        if (importLayoutFile(filename)) {
            m_infoCluster->setLogMessage(
                "LAYOUT: " + m_savedLayoutName + " (CUSTOM)");
        }
        else {
            m_infoCluster->setLogMessage("FAILED TO IMPORT LAYOUT");
        }
    }
#endif /* _WIN32 */
}

bool EngineSimApplication::importLayoutFile(const std::string &layoutPath) {
    namespace fs = std::filesystem;

    std::error_code ec;
    const fs::path assetsRoot = fs::weakly_canonical(fs::path(m_assetPath), ec);
    if (ec) return false;

    const fs::path chosen = fs::weakly_canonical(fs::path(layoutPath), ec);
    if (ec) return false;

    if (!fs::is_regular_file(chosen, ec) || ec) return false;

    // Drop the file into assets/layouts so it survives restarts and takes
    // part in the [F5] layout cycle.
    const fs::path layoutsDir = assetsRoot / "layouts";
    fs::create_directories(layoutsDir, ec);

    const fs::path dest = layoutsDir / chosen.filename();
    if (chosen != dest) {
        fs::copy_file(chosen, dest, fs::copy_options::overwrite_existing, ec);
        if (ec) return false;
    }

    scanLayouts();

    const std::string name = NameFromStem(dest.stem().string());
    for (int i = 0; i < (int)m_customLayouts.size(); ++i) {
        if (m_customLayouts[i].name == name) {
            m_layoutIndex = LayoutCount + i;
            m_savedLayoutName = name;
            m_settingsDirty = true;
            return true;
        }
    }
    return false;
}

bool EngineSimApplication::loadEngineScriptFile(const std::string &scriptPath) {
    namespace fs = std::filesystem;

    std::error_code ec;
    const fs::path assetsRoot = fs::weakly_canonical(fs::path(m_assetPath), ec);
    if (ec) return false;

    const fs::path chosen = fs::weakly_canonical(fs::path(scriptPath), ec);
    if (ec) return false;

    if (!fs::is_regular_file(chosen, ec) || ec) return false;

    fs::path relative = chosen.lexically_relative(assetsRoot);
    std::string relativeStr = relative.generic_string();
    if (relativeStr.empty() || relativeStr.rfind("..", 0) == 0) {
        // The chosen script lives outside of the assets directory. Copy it in
        // so that it can be imported by the loader script.
        const fs::path dest = assetsRoot / "_imported_engine.mr";
        fs::copy_file(chosen, dest, fs::copy_options::overwrite_existing, ec);
        if (ec) return false;

        relativeStr = "_imported_engine.mr";
    }

    const fs::path loaderPath = assetsRoot / "_loaded_engine.mr";
    {
        std::ofstream loaderFile(loaderPath, std::ios::out);
        if (!loaderFile.is_open()) return false;

        loaderFile
            << "import \"engine_sim.mr\"\n"
            << "import \"themes/default.mr\"\n"
            << "import \"" << relativeStr << "\"\n"
            << "\n"
            << "use_default_theme()\n"
            << "main()\n";

        loaderFile.close();
    }

    const std::string previousScriptPath = m_currentScriptPath;
    m_currentScriptPath = loaderPath.string();
    if (!loadScript()) {
        m_currentScriptPath = previousScriptPath;
        return false;
    }

    // Remember the script the user actually picked: the dyno report is
    // written next to it, and settings.cfg reloads it on the next start.
    m_loadedEngineScript = chosen.string();
    m_settingsDirty = true;

    // v1.7.0: load this engine's personal bests (drag ghost).
    loadPersonalBests();

    // v2.0.0: saved PBs can already have completed career events.
    careerCheckEvents();

    return true;
}

// -----------------------------------------------------------------------------
// Dyno run recorder
// -----------------------------------------------------------------------------

void EngineSimApplication::startDynoRun() {
    // Keep the previous pull around as the ghost curve on the torque/power
    // dyno graph ([N9] toggles it).
    if (m_dynoRun.samples.size() >= 2) {
        m_dynoGhostSamples = m_dynoRun.samples;
    }

    m_dynoRun = DynoRun();
    m_dynoRun.active = true;

    // The dyno clamps its speed to [dyno_min_speed, redline], so the sweep
    // starts at the minimum speed: sample on the 500 rpm grid above it. The
    // first fraction of a second is skipped - engaging the dyno brakes a
    // spinning engine down and that transient would poison the peaks.
    int startRpm = 0;
    if (m_iceEngine != nullptr) {
        startRpm = (int)units::toRpm(m_iceEngine->getDynoMinSpeed());
    }
    m_dynoRun.nextSampleRpm = ((startRpm / 500) + 1) * 500;
    m_dynoRun.settleRemaining = 0.35;
}

void EngineSimApplication::cancelDynoRun() {
    m_dynoRun.active = false;
    m_dynoRun.samples.clear();
}

void EngineSimApplication::updateDynoRun(double dt) {
    if (!m_dynoRun.active || m_iceEngine == nullptr
        || m_simulator == nullptr)
    {
        return;
    }

    // Let the dyno brake-in transient pass before recording anything.
    if (m_dynoRun.settleRemaining > 0.0) {
        m_dynoRun.settleRemaining -= dt;
        return;
    }

    const double rpm = std::abs(m_iceEngine->getRpm());
    const double torque = m_simulator->getFilteredDynoTorque();
    const double power = m_simulator->getDynoPower();
    const double boost = std::fmax(
        m_iceEngine->getManifoldPressure() - units::pressure(1.0, units::atm),
        0.0);

    // Sample on the dyno's own speed target, which ramps up during the pull.
    const double sweepRpm = units::toRpm(m_dynoSpeed);

    if (rpm > m_dynoRun.maxRpm) m_dynoRun.maxRpm = rpm;

    if (torque > m_dynoRun.peakTorque) {
        m_dynoRun.peakTorque = torque;
        m_dynoRun.peakTorqueRpm = rpm;
    }
    if (power > m_dynoRun.peakPower) {
        m_dynoRun.peakPower = power;
        m_dynoRun.peakPowerRpm = rpm;
    }
    if (boost > m_dynoRun.peakBoost) {
        m_dynoRun.peakBoost = boost;
        m_dynoRun.peakBoostRpm = rpm;
    }

    // One table row per 500 rpm of dyno sweep (the row shows the engine rpm
    // the engine was actually turning at that point).
    while (sweepRpm >= (double)m_dynoRun.nextSampleRpm
        && m_dynoRun.samples.size() < 64)
    {
        DynoRunSample sample;
        sample.rpm = rpm;
        sample.torque = torque;
        sample.power = power;
        sample.boost = boost;
        m_dynoRun.samples.push_back(sample);
        m_dynoRun.nextSampleRpm += 500;
    }
}

std::string EngineSimApplication::getEngineScriptPath() const {
    namespace fs = std::filesystem;

    if (!m_loadedEngineScript.empty()) {
        return m_loadedEngineScript;
    }

    // The default script (assets/main.mr) imports the engine it runs; use
    // the imported engine script so the report lands next to the engine.
    std::ifstream script(m_currentScriptPath);
    std::string line;
    while (std::getline(script, line)) {
        if (line.find("import") == std::string::npos) continue;

        const size_t openQuote = line.find('"');
        if (openQuote == std::string::npos) continue;
        const size_t closeQuote = line.find('"', openQuote + 1);
        if (closeQuote == std::string::npos) continue;

        const std::string target =
            line.substr(openQuote + 1, closeQuote - openQuote - 1);
        if (target.find("engines/") == std::string::npos) continue;

        std::error_code ec;
        const fs::path base = fs::weakly_canonical(
            fs::path(m_currentScriptPath), ec).parent_path();
        if (ec) return m_currentScriptPath;
        return (base / target).lexically_normal().string();
    }

    return m_currentScriptPath;
}

void EngineSimApplication::finishDynoRun() {
    m_dynoRun.active = false;

    if (m_iceEngine == nullptr) return;

    // The engine never pulled: nothing to report.
    if (m_dynoRun.peakTorque <= 0.0) return;

    namespace fs = std::filesystem;
    std::error_code ec;

    const fs::path enginePath = fs::weakly_canonical(
        fs::path(getEngineScriptPath()), ec);
    if (ec || enginePath.empty()) {
        m_infoCluster->setLogMessage("DYNO RUN: COULD NOT FIND THE ENGINE FILE");
        return;
    }

    const fs::path outPath = enginePath.parent_path()
        / (enginePath.stem().string() + "_dyno.txt");

    std::ofstream out(outPath, std::ios::out);
    if (!out.is_open()) {
        m_infoCluster->setLogMessage(
            "DYNO RUN: FAILED TO WRITE " + outPath.filename().string());
        return;
    }

    char timeBuffer[64] = "";
    const std::time_t now = std::time(nullptr);
    std::tm localTime = {};
#ifdef _MSC_VER
    localtime_s(&localTime, &now);
#else
    localTime = *std::localtime(&now);
#endif
    std::strftime(timeBuffer, sizeof(timeBuffer), "%Y-%m-%d %H:%M:%S", &localTime);

    std::ostringstream ss;
    ss << "ES2D TURBO VERSION v" << s_buildVersion << " - DYNO RUN\n";
    ss << "========================================\n\n";
    ss << "Engine  : " << m_iceEngine->getName() << "\n";
    ss << "Script  : " << enginePath.filename().string() << "\n";
    ss << "Date    : " << timeBuffer << "\n\n";

    ss << std::fixed << std::setprecision(1);
    ss << "PEAK TORQUE : " << units::convert(m_dynoRun.peakTorque, units::Nm)
       << " Nm (" << units::convert(m_dynoRun.peakTorque, units::ft_lb)
       << " lb-ft) @ " << std::setprecision(0) << m_dynoRun.peakTorqueRpm
       << " rpm\n";

    ss << std::setprecision(1);
    ss << "PEAK POWER  : " << units::convert(m_dynoRun.peakPower, units::hp)
       << " hp (" << units::convert(m_dynoRun.peakPower, units::kW)
       << " kW) @ " << std::setprecision(0) << m_dynoRun.peakPowerRpm
       << " rpm\n";

    if (m_dynoRun.peakBoost > units::pressure(0.01, units::bar)) {
        ss << std::setprecision(1);
        ss << "PEAK BOOST  : " << units::convert(m_dynoRun.peakBoost, units::psi)
           << " psi (" << std::setprecision(2)
           << units::convert(m_dynoRun.peakBoost, units::bar)
           << " bar) @ " << std::setprecision(0) << m_dynoRun.peakBoostRpm
           << " rpm\n";
    }
    else {
        ss << "PEAK BOOST  : n/a\n";
    }

    ss << std::setprecision(0);
    ss << "MAX RPM     : " << m_dynoRun.maxRpm << " rpm (redline "
       << units::toRpm(m_iceEngine->getRedline()) << " rpm)\n";

    ss << "\nRPM";
    ss << std::setw(16) << "Torque (Nm)"
       << std::setw(16) << "Torque (lb-ft)"
       << std::setw(13) << "Power (hp)"
       << std::setw(13) << "Power (kW)"
       << std::setw(13) << "Boost (psi)" << "\n";
    for (const DynoRunSample &sample : m_dynoRun.samples) {
        ss << std::setw(3) << std::setprecision(0) << sample.rpm
           << std::setw(16) << std::setprecision(1)
           << units::convert(sample.torque, units::Nm)
           << std::setw(16) << std::setprecision(1)
           << units::convert(sample.torque, units::ft_lb)
           << std::setw(13) << std::setprecision(1)
           << units::convert(sample.power, units::hp)
           << std::setw(13) << std::setprecision(1)
           << units::convert(sample.power, units::kW)
           << std::setw(13) << std::setprecision(1)
           << units::convert(sample.boost, units::psi)
           << "\n";
    }

    out << ss.str();
    out.close();

    m_infoCluster->setLogMessage(
        "DYNO RUN SAVED: " + outPath.filename().string());

    // v2.0.0: dyno pulls can complete career events.
    careerCheckEvents();
}

void EngineSimApplication::processEngineInput() {
    if (m_iceEngine == nullptr) {
        return;
    }

    const float dt = m_engine.GetFrameLength();
    const bool fineControlMode = m_engine.IsKeyDown(ysKey::Code::Space);

    const int mouseWheel = m_engine.GetMouseWheel();
    const int mouseWheelDelta = mouseWheel - m_lastMouseWheel;
    m_lastMouseWheel = mouseWheel;

    // v1.8.0: the audio trims moved to the AUDIO page (screen 6, [Tab]), so
    // these wheel hotkeys are free for live tuning.
    // The raw wheel delta is 120 per notch (WHEEL_DELTA): work in notches.
    const double wheelNotches = mouseWheelDelta / 120.0;
    bool fineControlInUse = false;
    if (m_engine.IsKeyDown(ysKey::Code::Z)) {
        // [Z] + wheel: turbo / blower whine pitch (0.50x .. 2.00x).
        if (mouseWheelDelta != 0) {
            const double step = fineControlMode ? 0.01 : 0.05;
            m_turboPitch = clamp(m_turboPitch + wheelNotches * step, 0.50, 2.00);
            applyTurboPitch();
            m_settingsDirty = true;

            char buffer[64];
            snprintf(buffer, sizeof(buffer), "TURBO PITCH: %.2fx", m_turboPitch);
            m_infoCluster->setLogMessage(buffer);
        }
        fineControlInUse = true;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::X)) {
        // [X] + wheel: live boost trim (10% .. 120% of max_boost).
        if (mouseWheelDelta != 0) {
            const double step = fineControlMode ? 0.01 : 0.05;
            m_boostTrim = clamp(m_boostTrim + wheelNotches * step, 0.10, 1.20);
            applyBoostTrim();
            m_settingsDirty = true;

            double targetBar = 0.0;
            for (int i = 0; i < m_iceEngine->getTurbochargerCount(); ++i) {
                Turbocharger *turbo = m_iceEngine->getTurbocharger(i);
                if (turbo != nullptr && turbo->isEnabled()) {
                    targetBar += turbo->getParameters().maxBoost * m_boostTrim / 100000.0;
                }
            }

            char buffer[96];
            if (m_iceEngine->getTurbochargerCount() > 0) {
                snprintf(buffer, sizeof(buffer), "BOOST TRIM: %.0f%% (%.2f BAR TARGET)",
                    m_boostTrim * 100.0, targetBar);
            }
            else {
                snprintf(buffer, sizeof(buffer), "BOOST TRIM: %.0f%% (NO BOOSTED ENGINE)",
                    m_boostTrim * 100.0);
            }
            m_infoCluster->setLogMessage(buffer);
        }
        fineControlInUse = true;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::C)) {
        // [C] + wheel: test driver launch rpm (100 rpm steps, 20 with Space).
        if (mouseWheelDelta != 0) {
            const double redline = units::toRpm(m_iceEngine->getRedline());
            double launch = (m_driverLaunchRpm > 0.0)
                ? m_driverLaunchRpm : redline * 0.55;
            launch += wheelNotches * (fineControlMode ? 20.0 : 100.0);
            launch = clamp(launch, 800.0, redline * 0.95);
            m_driverLaunchRpm = std::round(launch / 10.0) * 10.0;
            m_settingsDirty = true;

            char buffer[64];
            snprintf(buffer, sizeof(buffer), "TEST DRIVER LAUNCH RPM: %.0f", m_driverLaunchRpm);
            m_infoCluster->setLogMessage(buffer);
        }
        fineControlInUse = true;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::V)) {
        // [V] + wheel: test driver shift rpm (100 rpm steps, 20 with Space).
        if (mouseWheelDelta != 0) {
            const double redline = units::toRpm(m_iceEngine->getRedline());
            double shift = (m_driverShiftRpm > 0.0)
                ? m_driverShiftRpm : redline * 0.96;
            shift += wheelNotches * (fineControlMode ? 20.0 : 100.0);
            shift = clamp(shift, 1500.0, redline);
            m_driverShiftRpm = std::round(shift / 10.0) * 10.0;
            m_settingsDirty = true;

            char buffer[64];
            snprintf(buffer, sizeof(buffer), "TEST DRIVER SHIFT RPM: %.0f", m_driverShiftRpm);
            m_infoCluster->setLogMessage(buffer);
        }
        fineControlInUse = true;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::B)) {
        // [B] + wheel: test driver distance (1/4 mile -> 1/2 mile -> 1 mile).
        if (mouseWheelDelta != 0) {
            int distance = m_driverDistance + (wheelNotches > 0.0 ? 1 : -1);
            distance = ((distance % 3) + 3) % 3;
            m_driverDistance = distance;
            m_settingsDirty = true;

            static const char *kDistances[] = { "1/4 MILE", "1/2 MILE", "1 MILE" };
            m_infoCluster->setLogMessage(
                std::string("TEST DRIVER DISTANCE: ") + kDistances[distance]);
        }
        fineControlInUse = true;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::N)) {
        // [N] + wheel: test driver rolling start speed (OFF / 30 / 60 / 90 / 120 km/h).
        if (mouseWheelDelta != 0) {
            static const double kRollingSpeeds[] = { 0.0, 30.0, 60.0, 90.0, 120.0 };
            int index = 0;
            for (int i = 1; i < 5; ++i) {
                if (std::fabs(m_driverRollingKmh - kRollingSpeeds[i])
                    < std::fabs(m_driverRollingKmh - kRollingSpeeds[index]))
                {
                    index = i;
                }
            }
            index = (int)clamp(index + (wheelNotches > 0.0 ? 1 : -1), 0, 4);
            m_driverRollingKmh = kRollingSpeeds[index];
            m_settingsDirty = true;

            char buffer[64];
            if (m_driverRollingKmh > 0.0) {
                snprintf(buffer, sizeof(buffer), "TEST DRIVER ROLLING START: %.0f KM/H",
                    m_driverRollingKmh);
            }
            else {
                snprintf(buffer, sizeof(buffer), "TEST DRIVER ROLLING START: OFF");
            }
            m_infoCluster->setLogMessage(buffer);
        }
        fineControlInUse = true;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::G) && m_simulator->m_dyno.m_hold) {
        if (mouseWheelDelta > 0) {
            m_dynoSpeed += m_iceEngine->getDynoHoldStep();
        }
        else if (mouseWheelDelta < 0) {
            m_dynoSpeed -= m_iceEngine->getDynoHoldStep();
        }

        m_dynoSpeed = clamp(m_dynoSpeed, m_iceEngine->getDynoMinSpeed(), m_iceEngine->getDynoMaxSpeed());

        m_infoCluster->setLogMessage("[G] - Set dyno speed to " + std::to_string(units::toRpm(m_dynoSpeed)));
        fineControlInUse = true;
    }

    const double prevTargetThrottle = m_targetSpeedSetting;
    m_targetSpeedSetting = fineControlMode ? m_targetSpeedSetting : 0.0;
    if (m_engine.IsKeyDown(ysKey::Code::Q)) {
        m_targetSpeedSetting = 0.01;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::W)) {
        m_targetSpeedSetting = 0.1;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::E)) {
        m_targetSpeedSetting = 0.2;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::R)) {
        m_targetSpeedSetting = 1.0;
    }
    else if (fineControlMode && !fineControlInUse) {
        m_targetSpeedSetting = clamp(m_targetSpeedSetting + mouseWheelDelta * 0.0001);
    }

    if (prevTargetThrottle != m_targetSpeedSetting) {
        m_infoCluster->setLogMessage("Speed control set to " + std::to_string(m_targetSpeedSetting));
    }

    m_speedSetting = m_targetSpeedSetting * 0.5 + 0.5 * m_speedSetting;

    m_iceEngine->setSpeedControl(m_speedSetting);
    if (m_testDriver) {
        // Test driver: it owns the throttle while it runs.
        m_iceEngine->setSpeedControl(m_driverThrottle);
    }
    if (m_engine.ProcessKeyDown(ysKey::Code::M)) {
        const int currentLayer = getViewParameters().Layer0;
        if (currentLayer + 1 < m_iceEngine->getMaxDepth()) {
            setViewLayer(currentLayer + 1);
        }

        m_infoCluster->setLogMessage("[M] - Set render layer to " + std::to_string(getViewParameters().Layer0));
    }

    if (m_engine.ProcessKeyDown(ysKey::Code::OEM_Comma)) {
        if (getViewParameters().Layer0 - 1 >= 0)
            setViewLayer(getViewParameters().Layer0 - 1);

        m_infoCluster->setLogMessage("[,] - Set render layer to " + std::to_string(getViewParameters().Layer0));
    }

    if (m_engine.ProcessKeyDown(ysKey::Code::D)) {
        m_simulator->m_dyno.m_enabled = !m_simulator->m_dyno.m_enabled;

        // Engaged: start recording the pull. Disengaged by hand: drop it
        // (the report is only written when a run reaches the redline).
        if (m_simulator->m_dyno.m_enabled) {
            startDynoRun();

            // Bring the torque/power dyno graph to the front and clear the
            // previous pull.
            if (m_oscCluster != nullptr) {
                m_oscCluster->focusDynoScopes();
            }
        }
        else {
            cancelDynoRun();
        }

        const std::string msg = m_simulator->m_dyno.m_enabled
            ? "DYNOMOMETER ENABLED"
            : "DYNOMOMETER DISABLED";
        m_infoCluster->setLogMessage(msg);
    }

    if (m_engine.ProcessKeyDown(ysKey::Code::H)) {
        m_simulator->m_dyno.m_hold = !m_simulator->m_dyno.m_hold;

        const std::string msg = m_simulator->m_dyno.m_hold
            ? m_simulator->m_dyno.m_enabled ? "HOLD ENABLED" : "HOLD ON STANDBY [ENABLE DYNO. FOR HOLD]"
            : "HOLD DISABLED";
        m_infoCluster->setLogMessage(msg);
    }

    if (m_engine.ProcessKeyDown(ysKey::Code::L)) {
        if (m_iceEngine != nullptr) {
            IgnitionModule *ignition = m_iceEngine->getIgnitionModule();
            ignition->m_twoStepActive = !ignition->m_twoStepActive;
            m_infoCluster->setLogMessage(ignition->m_twoStepActive
                ? "2-STEP ENABLED" : "2-STEP DISABLED");
        }
    }

    // Launch control tuning: [Page Up] / [Page Down] raise / lower the
    // 2-step launch rpm (hold [Shift] for 500 rpm steps, otherwise 100).
    if (m_iceEngine != nullptr) {
        const bool twoStepUp = m_engine.ProcessKeyDown(ysKey::Code::PageUp);
        const bool twoStepDown = m_engine.ProcessKeyDown(ysKey::Code::PageDown);
        if (twoStepUp || twoStepDown) {
            IgnitionModule *ignition = m_iceEngine->getIgnitionModule();
            const double step = m_engine.IsKeyDown(ysKey::Code::Shift)
                ? units::rpm(500.0) : units::rpm(100.0);
            double twoStepRpm = units::toRpm(ignition->getTwoStepRpm())
                + (twoStepUp ? step : -step);
            twoStepRpm = clamp(twoStepRpm, 500.0,
                units::toRpm(m_iceEngine->getRedline()));
            ignition->setTwoStepRpm(units::rpm(twoStepRpm));
            m_infoCluster->setLogMessage(
                "2-STEP RPM SET TO " + std::to_string((int)twoStepRpm));
        }
    }

    if (m_engine.ProcessKeyDown(ysKey::Code::K)) {
        if (m_iceEngine != nullptr) {
            m_iceEngine->m_antiLag = !m_iceEngine->m_antiLag;
            m_infoCluster->setLogMessage(m_iceEngine->m_antiLag
                ? "ANTI-LAG ENABLED" : "ANTI-LAG DISABLED");
        }
    }

    // [O] exhaust cutout: bypasses the mufflers - louder, more direct and a
    // bit more free-flowing exhaust.
    if (m_engine.ProcessKeyDown(ysKey::Code::O)) {
        if (m_iceEngine != nullptr) {
            m_exhaustCutout = !m_exhaustCutout;
            m_iceEngine->setExhaustCutout(m_exhaustCutout);
            applyConvolution();
            m_settingsDirty = true;
            m_infoCluster->setLogMessage(m_exhaustCutout
                ? "EXHAUST CUTOUT OPEN" : "EXHAUST CUTOUT CLOSED");
        }
    }

    // [P] auto-shift (sequential gearbox mode) on / off.
    if (m_engine.ProcessKeyDown(ysKey::Code::P)) {
        m_autoShift = !m_autoShift;
        m_settingsDirty = true;
        m_infoCluster->setLogMessage(m_autoShift
            ? "AUTO-SHIFT ENABLED" : "AUTO-SHIFT DISABLED");
    }

    // [ / ] cycle the demo engines in assets/engines/turbo-mod-demos.
    if (m_engine.ProcessKeyDown(ysKey::Code::OEM_4)) {
        cycleDemoEngine(-1);
    }
    if (m_engine.ProcessKeyDown(ysKey::Code::OEM_6)) {
        cycleDemoEngine(+1);
    }

    // [J] consequences pack (knock + overboost cut) on / off.
    if (m_engine.ProcessKeyDown(ysKey::Code::J)) {
        m_consequences = !m_consequences;
        m_savedConsequences = m_consequences ? 1 : 0;
        m_settingsDirty = true;
        if (m_iceEngine != nullptr) {
            m_iceEngine->setConsequencesEnabled(m_consequences);
        }
        m_infoCluster->setLogMessage(m_consequences
            ? "CONSEQUENCES ON (KNOCK + OVERBOOST CUT)"
            : "CONSEQUENCES OFF (NO KNOCK / BOOST CUT)");
    }

    // [I] intercooler sprayer on / off.
    if (m_engine.ProcessKeyDown(ysKey::Code::I)) {
        m_intercoolerSpray = !m_intercoolerSpray;
        if (m_iceEngine != nullptr) {
            m_iceEngine->setIntercoolerSpray(m_intercoolerSpray);
        }
        m_infoCluster->setLogMessage(m_intercoolerSpray
            ? "INTERCOOLER SPRAYER ON" : "INTERCOOLER SPRAYER OFF");
    }

    // [Left] / [Right] traction control strength (0 .. 1, 10% steps).
    if (m_vehicle != nullptr) {
        const bool tcDown = m_engine.ProcessKeyDown(ysKey::Code::Left);
        const bool tcUp = m_engine.ProcessKeyDown(ysKey::Code::Right);
        if (tcDown || tcUp) {
            double tc = std::round(m_vehicle->getTractionControl() * 10.0) / 10.0;
            tc = std::fmin(1.0, std::fmax(0.0, tc + (tcUp ? 0.1 : -0.1)));
            m_vehicle->setTractionControl(tc);
            m_tractionControlUser = tc;
            m_savedTractionControl = tc;
            m_settingsDirty = true;

            char buffer[64];
            snprintf(buffer, sizeof(buffer), "TRACTION CONTROL: %.2f", tc);
            m_infoCluster->setLogMessage(buffer);
        }
    }

    // [F4] / [F5] theme & layout cycling was replaced by the STYLE screen in
    // v1.7.0 (STYLE button on the dash, or [Tab]).

    // Consequences pack status messages (only on the rising edge).
    {
        const bool overboost = m_iceEngine->isOverboostCut();
        const bool knocking = m_iceEngine->isKnocking();
        if (overboost && !m_wasOverboost) {
            m_infoCluster->setLogMessage("OVERBOOST - BOOST CUT!");
        }
        else if (knocking && !m_wasKnocking) {
            m_infoCluster->setLogMessage("KNOCK - SPARK CUT!");
        }
        m_wasOverboost = overboost;
        m_wasKnocking = knocking;
    }

    // Nitrous: [N6] arms the bottle, hold [N7] to spray.
    if (m_iceEngine != nullptr) {
        if (m_iceEngine->hasNitrous()) {
            if (m_engine.ProcessKeyDown(ysKey::Code::N6)) {
                m_nitrousArmed = !m_nitrousArmed;
                m_nitrousEmptyWarned = false;
                m_infoCluster->setLogMessage(m_nitrousArmed
                    ? "NITROUS ARMED - HOLD [N7] TO SPRAY"
                    : "NITROUS SAFE");
            }

            const double remaining = m_iceEngine->getNitrousRemaining();
            const bool firing = m_nitrousArmed && remaining > 0.0
                && m_engine.IsKeyDown(ysKey::Code::N7);
            m_iceEngine->setNitrousFiring(firing);

            if (m_nitrousWasFiring && !firing && m_nitrousArmed
                && remaining <= 0.0 && !m_nitrousEmptyWarned)
            {
                m_nitrousEmptyWarned = true;
                m_infoCluster->setLogMessage("NITROUS EMPTY");
            }
            m_nitrousWasFiring = firing;
        }
        else {
            m_iceEngine->setNitrousFiring(false);
        }
    }

    // [N8] test driver (auto acceleration run), [N9] dyno ghost overlay.
    if (m_engine.ProcessKeyDown(ysKey::Code::N8)) {
        m_testDriver = !m_testDriver;
        m_testDriverState = 0;
        m_testDriverTimer = 0.0;
        if (m_testDriver) {
            m_testDriverPrevAutoShift = m_autoShift;
            m_autoShift = true;

            static const char *kDistances[] = { "1/4 MILE", "1/2 MILE", "1 MILE" };
            char buffer[96];
            snprintf(buffer, sizeof(buffer), "TEST DRIVER ON - %s%s",
                kDistances[(m_driverDistance >= 0 && m_driverDistance <= 2) ? m_driverDistance : 0],
                (m_driverRollingKmh > 0.0) ? " (ROLLING START)" : "");
            m_infoCluster->setLogMessage(buffer);
        }
        else {
            m_autoShift = m_testDriverPrevAutoShift;
            m_driverThrottle = 0.0;
            m_driverClutch = 1.0;
            m_driverStarter = false;
            m_driverBrake = 0.0;
            // v2.2.0: switching the driver off cancels a running mission.
            if (m_careerMission >= 0) {
                if (CareerEvents[m_careerMission].type != 0) {
                    m_driverDistance = m_careerMissionPrevDistance;
                    m_driverRollingKmh = m_careerMissionPrevRolling;
                }
                m_careerMission = -1;
            }
            m_infoCluster->setLogMessage("TEST DRIVER OFF");
        }
    }
    if (m_engine.ProcessKeyDown(ysKey::Code::N9)) {
        m_dynoGhostVisible = !m_dynoGhostVisible;
        m_infoCluster->setLogMessage(m_dynoGhostVisible
            ? "DYNO GHOST ON" : "DYNO GHOST OFF");
    }

    if (m_simulator->m_dyno.m_enabled) {
        updateDynoRun(dt);

        if (!m_simulator->m_dyno.m_hold) {
            if (m_simulator->getFilteredDynoTorque() > units::torque(1.0, units::ft_lb)) {
                m_dynoSpeed += units::rpm(500) * dt;
            }
            else {
                m_dynoSpeed *= (1 / (1 + dt));
            }

            if (m_dynoSpeed > m_iceEngine->getRedline()) {
                // The pull reached the redline: write the report next to
                // the engine script.
                finishDynoRun();
                m_simulator->m_dyno.m_enabled = false;
                m_dynoSpeed = units::rpm(0);
            }
        }
    }
    else {
        if (!m_simulator->m_dyno.m_hold) {
            m_dynoSpeed = units::rpm(0);
        }
    }

    m_dynoSpeed = clamp(m_dynoSpeed, m_iceEngine->getDynoMinSpeed(), m_iceEngine->getDynoMaxSpeed());
    m_simulator->m_dyno.m_rotationSpeed = m_dynoSpeed;

    const bool prevStarterEnabled = m_simulator->m_starterMotor.m_enabled;
    if (m_engine.IsKeyDown(ysKey::Code::S)) {
        m_simulator->m_starterMotor.m_enabled = true;
    }
    else {
        m_simulator->m_starterMotor.m_enabled = false;
    }

    if (prevStarterEnabled != m_simulator->m_starterMotor.m_enabled) {
        const std::string msg = m_simulator->m_starterMotor.m_enabled
            ? "STARTER ENABLED"
            : "STARTER DISABLED";
        m_infoCluster->setLogMessage(msg);
    }

    if (m_testDriver) {
        // Test driver: it cranks the engine if it is not running.
        m_simulator->m_starterMotor.m_enabled = m_driverStarter;
    }

    if (m_engine.ProcessKeyDown(ysKey::Code::A)) {
        m_simulator->getEngine()->getIgnitionModule()->m_enabled =
            !m_simulator->getEngine()->getIgnitionModule()->m_enabled;

        const std::string msg = m_simulator->getEngine()->getIgnitionModule()->m_enabled
            ? "IGNITION ENABLED"
            : "IGNITION DISABLED";
        m_infoCluster->setLogMessage(msg);
    }

    if (m_engine.ProcessKeyDown(ysKey::Code::Up)) {
        m_simulator->getTransmission()->changeGear(m_simulator->getTransmission()->getGear() + 1);

        m_infoCluster->setLogMessage(
            "UPSHIFTED TO " + std::to_string(m_simulator->getTransmission()->getGear() + 1));
    }
    else if (m_engine.ProcessKeyDown(ysKey::Code::Down)) {
        m_simulator->getTransmission()->changeGear(m_simulator->getTransmission()->getGear() - 1);

        if (m_simulator->getTransmission()->getGear() != -1) {
            m_infoCluster->setLogMessage(
                "DOWNSHIFTED TO " + std::to_string(m_simulator->getTransmission()->getGear() + 1));
        }
        else {
            m_infoCluster->setLogMessage("SHIFTED TO NEUTRAL");
        }
    }

    // Auto-shift (sequential gearbox mode, [P]): shift up near the top of the
    // rev range and down again when the rpm falls, without over-revving the
    // engine on the downshift. The thresholds come from the transmission
    // script inputs (upshift_rpm / downshift_rpm; 0 = derived from redline).
    if (m_autoShift
        && m_simulator != nullptr
        && m_simulator->getTransmission() != nullptr
        && m_simulator->getEngine() != nullptr)
    {
        Transmission *transmission = m_simulator->getTransmission();
        Engine *engine = m_simulator->getEngine();
        const int gear = transmission->getGear();
        const int gearCount = transmission->getGearCount();
        // Engine::getRpm() already returns rpm.
        const double rpm = std::abs(engine->getRpm());
        const double redline = units::toRpm(engine->getRedline());

        // v1.8.0: the test driver's shift rpm ([V] + wheel) overrides the
        // transmission's upshift threshold while the driver is running.
        const double upRpm = (m_testDriver && m_driverShiftRpm > 0.0)
            ? std::fmin(redline, m_driverShiftRpm)
            : (transmission->getUpshiftRpm() > 0.0)
                ? units::toRpm(transmission->getUpshiftRpm())
                : redline * 0.96;
        const double downRpm = (transmission->getDownshiftRpm() > 0.0)
            ? units::toRpm(transmission->getDownshiftRpm())
            : upRpm * 0.55;

        if (gear >= 0 && gear + 1 < gearCount && rpm >= upRpm) {
            transmission->changeGear(gear + 1);
            m_infoCluster->setLogMessage(
                "AUTO UPSHIFT TO " + std::to_string(gear + 2));
        }
        else if (gear > 0 && rpm < downRpm) {
            const double currentRatio = transmission->getGearRatio(gear);
            const double lowerRatio = transmission->getGearRatio(gear - 1);
            const double afterShiftRpm = (currentRatio > 0.0)
                ? rpm * lowerRatio / currentRatio
                : 0.0;

            // Only downshift if the lower gear will not over-rev the engine.
            if (afterShiftRpm < redline * 0.98) {
                transmission->changeGear(gear - 1);
                m_infoCluster->setLogMessage(
                    "AUTO DOWNSHIFT TO " + std::to_string(gear));
            }
        }
    }

    if (m_engine.IsKeyDown(ysKey::Code::T)) {
        m_targetClutchPressure -= 0.2 * dt;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::U)) {
        m_targetClutchPressure += 0.2 * dt;
    }
    else if (m_engine.IsKeyDown(ysKey::Code::Shift)) {
        m_targetClutchPressure = 0.0;
        m_infoCluster->setLogMessage("CLUTCH DEPRESSED");
    }
    else if (!m_engine.IsKeyDown(ysKey::Code::Y)) {
        m_targetClutchPressure = 1.0;
    }

    m_targetClutchPressure = clamp(m_targetClutchPressure);

    if (m_testDriver) {
        // Test driver: it dumps the clutch for the launch.
        m_targetClutchPressure = m_driverClutch;
    }

    double clutchRC = 0.001;
    if (m_engine.IsKeyDown(ysKey::Code::Space)) {
        clutchRC = 1.0;
    }

    const double clutch_s = dt / (dt + clutchRC);
    m_clutchPressure = m_clutchPressure * (1 - clutch_s) + m_targetClutchPressure * clutch_s;
    m_simulator->getTransmission()->setClutchPressure(m_clutchPressure);

    // Hold [.] to apply the brakes.
    if (m_simulator->getVehicle() != nullptr) {
        if (m_testDriver) {
            // Test driver: it brakes to a stop after the run.
            m_simulator->getVehicle()->setBrake(m_driverBrake);
        }
        else if (m_engine.IsKeyDown(ysKey::Code::OEM_Period)) {
            m_simulator->getVehicle()->setBrake(1.0);

            if (m_engine.ProcessKeyDown(ysKey::Code::OEM_Period)) {
                m_infoCluster->setLogMessage("[.] - BRAKES APPLIED");
            }
        }
        else {
            m_simulator->getVehicle()->setBrake(0.0);
        }
    }

    // Test driver state machine (it sets m_driver* for the next frame).
    updateTestDriver(dt);
}

void EngineSimApplication::renderScene() {
    getShaders()->ResetBaseColor();
    getShaders()->SetObjectTransform(ysMath::LoadIdentity());

    m_textRenderer.SetColor(ysColor::linearToSrgb(m_foreground));
    m_shaders.SetClearColor(ysColor::linearToSrgb(m_shadow));

    // v2.1.0: the script editor screen draws in Roboto; every other screen
    // keeps the default console font. One font per frame: the UI batch is
    // rendered with a single font texture.
    {
        dbasic::Font *consoleFont = m_engine.GetConsole()->GetFont();
        dbasic::Font *want = (m_screen == ScreenEditor && m_scriptFont != nullptr)
            ? m_scriptFont : consoleFont;
        if (want != nullptr && m_textRenderer.GetFont() != want) {
            m_textRenderer.SetFont(want);
        }
    }

    const int screenWidth = m_engine.GetGameWindow()->GetGameWidth();
    const int screenHeight = m_engine.GetGameWindow()->GetGameHeight();
    const float aspectRatio = screenWidth / (float)screenHeight;

    const Point cameraPos = m_engineView->getCameraPosition();
    m_shaders.m_cameraPosition = ysMath::LoadVector(cameraPos.x, cameraPos.y);

    m_shaders.CalculateUiCamera(screenWidth, screenHeight);

    // v2.2.0: the floating MAIN MENU button and the dash quick-jump buttons
    // (AUDIO / ENGINE SPEC / CAREER HUB) are positioned per screen below;
    // start them hidden every frame so no screen leaks stale buttons.
    m_mainMenuButton->setActive(false);
    m_audioButton->setActive(false);
    m_specButton->setActive(false);
    m_hubButton->setActive(false);

    // v2.2.0: the floating MAIN MENU button: top-right corner, small.
    const float mmRight = (float)screenWidth - 14.0f;
    const float mmLeft = mmRight - 150.0f;
    const float mmTop = (float)screenHeight - 14.0f;
    const float mmBottom = mmTop - 34.0f;

    if (m_screen == 0) {

        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_windowBounds = windowBounds;
        m_hasWindowBounds = true;

        // Dash screen: the active layout ([F5]: built-in presets + custom
        // assets/layouts/*.layout files) decides where everything goes.
        m_engineView->setVisible(false);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_stylePanel->setActive(false);
        m_demoPanel->setActive(false);
        m_audioPanel->setActive(false);
        m_specPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_careerPanel->setActive(false);
        m_editorPanel->setActive(false);
        m_builderPanel->setActive(false);

        // Per-element overrides: only custom layouts use them.
        for (int i = 0; i < (int)DashElement::Count; ++i) {
            m_elementOverrides[i] = DashElementOverride();
        }

        if (m_layoutIndex >= LayoutCount
            && m_layoutIndex - LayoutCount >= (int)m_customLayouts.size())
        {
            m_layoutIndex = 0;   // the layout list shrank (file removed)
        }

        // Custom layouts build on the Default preset: anything they don't
        // mention stays where the default dash puts it.
        const LayoutPreset &layout = (m_layoutIndex >= LayoutCount)
            ? LayoutPresets[0]
            : LayoutPresets[m_layoutIndex];

        if (m_layoutIndex >= LayoutCount) {
            const CustomLayout &cl = m_customLayouts[m_layoutIndex - LayoutCount];
            for (const LayoutOverride &o : cl.overrides) {
                DashElementOverride &t = m_elementOverrides[o.element];
                if (o.hasRect) {
                    t.hasRect = true;
                    t.hidden = false;
                    t.x = o.x; t.y = o.y; t.w = o.w; t.h = o.h;
                }
                else if (o.hasAccent) {
                    // `color <id> 0xRRGGBB` (v1.7.0 accent colour override).
                    t.hasAccent = true;
                    t.accentColor = ysColor::srgbiToLinear(o.accent);
                }
                else {
                    t.hidden = o.hidden;
                }
            }

            // Children inherit their cluster's accent colour unless they
            // have one of their own.
            for (const DashElementName &e : DashElementNames) {
                const int parent = DashElementParent(e.id);
                if (parent < 0) continue;

                DashElementOverride &t = m_elementOverrides[(int)e.id];
                const DashElementOverride &pt = m_elementOverrides[parent];
                if (!t.hasAccent && pt.hasAccent) {
                    t.hasAccent = true;
                    t.accentColor = pt.accentColor;
                }
            }
        }

        // Accent colours of the block-level elements (the clusters apply the
        // child accents in their own render functions).
        applyDashAccent(DashElement::EngineView, m_engineView);
        applyDashAccent(DashElement::RightCluster, m_rightGaugeCluster);
        applyDashAccent(DashElement::OscCluster, m_oscCluster);
        applyDashAccent(DashElement::PerfCluster, m_performanceCluster);
        applyDashAccent(DashElement::LoadCluster, m_loadSimulationCluster);
        applyDashAccent(DashElement::MixerCluster, m_mixerCluster);
        applyDashAccent(DashElement::InfoCluster, m_infoCluster);

        auto applyClusterBounds = [this](int element, const Bounds &bounds) {
            switch (element) {
                case LayoutEngine:
                    m_engineView->setDrawFrame(true);
                    m_engineView->setBounds(bounds);
                    m_engineView->setLocalPosition({ 0, 0 });
                    m_engineView->setVisible(true);
                    break;
                case LayoutRight:
                    m_rightGaugeCluster->m_bounds = bounds;
                    m_rightGaugeCluster->setVisible(true);
                    break;
                case LayoutOsc:
                    m_oscCluster->m_bounds = bounds;
                    m_oscCluster->setVisible(true);
                    break;
                case LayoutPerf:
                    m_performanceCluster->m_bounds = bounds;
                    m_performanceCluster->setVisible(true);
                    break;
                case LayoutLoadSim:
                    m_loadSimulationCluster->m_bounds = bounds;
                    m_loadSimulationCluster->setVisible(true);
                    break;
                case LayoutMixer:
                    m_mixerCluster->m_bounds = bounds;
                    m_mixerCluster->setVisible(true);
                    break;
                case LayoutInfo:
                    m_infoCluster->m_bounds = bounds;
                    m_infoCluster->setVisible(true);
                    break;
                default:
                    break;
            }
        };

        // Preset / default cluster rects (skipping blocks the layout moved
        // or hid).
        for (int i = 0; i < layout.count; ++i) {
            const LayoutRect &r = layout.rects[i];
            const DashElementOverride &o = m_elementOverrides[r.element];
            if (o.hidden || o.hasRect) continue;

            applyClusterBounds(r.element, windowBounds
                .horizontalSplit(r.x0, r.x1)
                .verticalSplit(r.y0, r.y1));
        }

        // Cluster blocks moved by a custom layout.
        for (int e = 0; e <= (int)DashElement::InfoCluster; ++e) {
            const DashElementOverride &o = m_elementOverrides[e];
            if (o.hidden || !o.hasRect) continue;

            applyClusterBounds(e, windowBounds
                .horizontalSplit(o.x, o.x + o.w)
                .verticalSplit(o.y, o.y + o.h));
        }

        // LOAD ENGINE / KEYBINDS / STYLE / DEMOS / AUDIO / ENGINE SPEC /
        // IMPORT THEME / IMPORT LAYOUT live in the info cluster when it is
        // shown (v2.2.0: 4x2 grid - [Tab] no longer cycles these pages).
        // Career mode swaps LOAD ENGINE for CAREER HUB and hides DEMOS.
        if (m_infoCluster->isVisible()) {
            Grid infoGrid;
            infoGrid.h_cells = 6;
            infoGrid.v_cells = 4;
            const Bounds titleBounds = infoGrid.get(m_infoCluster->m_bounds, 1, 0, 5, 2);
            const Bounds buttonArea =
                titleBounds.verticalSplit(0.0f, 0.60f).horizontalSplit(0.62f, 1.0f);
            const Bounds buttonRow1 = buttonArea.verticalSplit(0.75f, 1.0f);
            const Bounds buttonRow2 = buttonArea.verticalSplit(0.50f, 0.75f);
            const Bounds buttonRow3 = buttonArea.verticalSplit(0.25f, 0.50f);
            const Bounds buttonRow4 = buttonArea.verticalSplit(0.0f, 0.25f);
            const bool career = (m_gameMode == GameMode::Career);

            if (career) {
                m_hubButton->m_bounds =
                    buttonRow1.horizontalSplit(0.0f, 0.48f).inset(2.0f);
                m_hubButton->setActive(true);
            }
            else {
                m_loadEngineButton->m_bounds =
                    buttonRow1.horizontalSplit(0.0f, 0.48f).inset(2.0f);
                m_loadEngineButton->setActive(true);
            }
            m_keybindsButton->m_bounds =
                buttonRow1.horizontalSplit(0.52f, 1.0f).inset(2.0f);
            m_keybindsButton->setActive(true);
            m_styleButton->m_bounds =
                buttonRow2.horizontalSplit(0.0f, 0.48f).inset(2.0f);
            m_styleButton->setActive(true);
            if (!career) {
                m_demoButton->m_bounds =
                    buttonRow2.horizontalSplit(0.52f, 1.0f).inset(2.0f);
                m_demoButton->setActive(true);
            }
            m_audioButton->m_bounds =
                buttonRow3.horizontalSplit(0.0f, 0.48f).inset(2.0f);
            m_audioButton->setActive(true);
            m_specButton->m_bounds =
                buttonRow3.horizontalSplit(0.52f, 1.0f).inset(2.0f);
            m_specButton->setActive(true);
            m_importThemeButton->m_bounds =
                buttonRow4.horizontalSplit(0.0f, 0.48f).inset(2.0f);
            m_importThemeButton->setActive(true);
            m_importLayoutButton->m_bounds =
                buttonRow4.horizontalSplit(0.52f, 1.0f).inset(2.0f);
            m_importLayoutButton->setActive(true);
        }

        // v2.2.0: the floating MAIN MENU button (top-right corner).
        m_mainMenuButton->m_bounds = Bounds(mmLeft, mmRight, mmBottom, mmTop);
        m_mainMenuButton->setActive(true);

        if (m_oscCluster->isVisible()) {
            m_oscCluster->activate();
        }

    }
    else if (m_screen == 1) {
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_engineView->setDrawFrame(false);
        m_engineView->setBounds(windowBounds);
        m_engineView->setLocalPosition({ 0, 0 });
        m_engineView->activate();

        m_engineView->setVisible(true);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_stylePanel->setActive(false);
        m_demoPanel->setActive(false);
        m_audioPanel->setActive(false);
        m_specPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_careerPanel->setActive(false);
        m_editorPanel->setActive(false);
        m_builderPanel->setActive(false);
        m_builderPanel->setActive(false);

        // v2.2.0: MAIN MENU button in the top-right corner of the engine view.
        m_mainMenuButton->m_bounds = Bounds(mmLeft, mmRight, mmBottom, mmTop);
        m_mainMenuButton->setActive(true);
    }
    else if (m_screen == 2) {
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        Grid grid;
        grid.v_cells = 1;
        grid.h_cells = 3;
        m_engineView->setDrawFrame(true);
        m_engineView->setBounds(grid.get(windowBounds, 0, 0, 2, 1));
        m_engineView->setLocalPosition({ 0, 0 });
        m_engineView->activate();

        m_rightGaugeCluster->m_bounds = grid.get(windowBounds, 2, 0, 1, 1);

        m_engineView->setVisible(true);
        m_rightGaugeCluster->setVisible(true);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_stylePanel->setActive(false);
        m_demoPanel->setActive(false);
        m_audioPanel->setActive(false);
        m_specPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_careerPanel->setActive(false);
        m_editorPanel->setActive(false);
        m_builderPanel->setActive(false);
        m_builderPanel->setActive(false);

        // v2.2.0: MAIN MENU button at the top-right of the ENGINE VIEW (the
        // view spans the left 2/3 of the window), so it no longer covers
        // the tachometer / firing-order gauges in the right column.
        m_mainMenuButton->m_bounds = Bounds(
            (float)screenWidth * 2.0f / 3.0f - 164.0f,
            (float)screenWidth * 2.0f / 3.0f - 14.0f,
            mmBottom, mmTop);
        m_mainMenuButton->setActive(true);
    }
    else if (m_screen == 3) {
        // Keybinds screen: one page listing every key binding.
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_engineView->setDrawFrame(false);
        m_engineView->setBounds(windowBounds);
        m_engineView->setLocalPosition({ 0, 0 });

        m_engineView->setVisible(false);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_stylePanel->setActive(false);
        m_demoPanel->setActive(false);
        m_audioPanel->setActive(false);
        m_specPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_careerPanel->setActive(false);
        m_editorPanel->setActive(false);
        m_builderPanel->setActive(false);

        m_keybindsPanel->m_bounds = windowBounds;
        m_keybindsPanel->activate();
        m_keybindsPanel->setActive(true);

        // v2.2.0: MAIN MENU button on every screen.
        m_mainMenuButton->m_bounds = Bounds(mmLeft, mmRight, mmBottom, mmTop);
        m_mainMenuButton->setActive(true);
    }
    else if (m_screen == 4) {
        // STYLE screen (v1.7.0): every theme and layout as a clickable card.
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_engineView->setDrawFrame(false);
        m_engineView->setBounds(windowBounds);
        m_engineView->setLocalPosition({ 0, 0 });

        m_engineView->setVisible(false);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_demoPanel->setActive(false);
        m_audioPanel->setActive(false);
        m_specPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_careerPanel->setActive(false);
        m_editorPanel->setActive(false);
        m_builderPanel->setActive(false);

        m_stylePanel->m_bounds = windowBounds;
        m_stylePanel->activate();
        m_stylePanel->setActive(true);

        // v2.2.0: MAIN MENU button on every screen.
        m_mainMenuButton->m_bounds = Bounds(mmLeft, mmRight, mmBottom, mmTop);
        m_mainMenuButton->setActive(true);
    }
    else if (m_screen == 5) {
        // DEMOS screen (v1.7.0): the demo engine browser.
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_engineView->setDrawFrame(false);
        m_engineView->setBounds(windowBounds);
        m_engineView->setLocalPosition({ 0, 0 });

        m_engineView->setVisible(false);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_stylePanel->setActive(false);
        m_audioPanel->setActive(false);
        m_specPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_careerPanel->setActive(false);
        m_editorPanel->setActive(false);
        m_builderPanel->setActive(false);

        m_demoPanel->m_bounds = windowBounds;
        m_demoPanel->activate();
        m_demoPanel->setActive(true);

        // v2.2.0: MAIN MENU button on every screen.
        m_mainMenuButton->m_bounds = Bounds(mmLeft, mmRight, mmBottom, mmTop);
        m_mainMenuButton->setActive(true);
    }
    else if (m_screen == 6) {
        // AUDIO screen (v1.8.0): the audio mixer page (replaces the old
        // [Z]/[X]/[C]/[V]/[B]/[N] + wheel hotkeys).
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_engineView->setDrawFrame(false);
        m_engineView->setBounds(windowBounds);
        m_engineView->setLocalPosition({ 0, 0 });

        m_engineView->setVisible(false);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_stylePanel->setActive(false);
        m_demoPanel->setActive(false);
        m_specPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_careerPanel->setActive(false);
        m_editorPanel->setActive(false);
        m_builderPanel->setActive(false);

        m_audioPanel->m_bounds = windowBounds;
        m_audioPanel->activate();
        m_audioPanel->setActive(true);

        // v2.2.0: MAIN MENU button on every screen.
        m_mainMenuButton->m_bounds = Bounds(mmLeft, mmRight, mmBottom, mmTop);
        m_mainMenuButton->setActive(true);
    }
    else if (m_screen == 7) {
        // ENGINE SPEC screen (v1.8.0): a read-only card of the loaded engine.
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_engineView->setDrawFrame(false);
        m_engineView->setBounds(windowBounds);
        m_engineView->setLocalPosition({ 0, 0 });

        m_engineView->setVisible(false);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_stylePanel->setActive(false);
        m_demoPanel->setActive(false);
        m_audioPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_careerPanel->setActive(false);
        m_editorPanel->setActive(false);
        m_builderPanel->setActive(false);

        m_specPanel->m_bounds = windowBounds;
        m_specPanel->activate();
        m_specPanel->setActive(true);

        // v2.2.0: MAIN MENU button on every screen.
        m_mainMenuButton->m_bounds = Bounds(mmLeft, mmRight, mmBottom, mmTop);
        m_mainMenuButton->setActive(true);
    }
    else if (m_screen == 8) {
        // MAIN MENU (v2.0.0): CREATIVE MODE or CAREER MODE.
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_engineView->setDrawFrame(false);
        m_engineView->setBounds(windowBounds);
        m_engineView->setLocalPosition({ 0, 0 });

        m_engineView->setVisible(false);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_stylePanel->setActive(false);
        m_demoPanel->setActive(false);
        m_audioPanel->setActive(false);
        m_specPanel->setActive(false);
        m_careerPanel->setActive(false);
        m_editorPanel->setActive(false);
        m_builderPanel->setActive(false);

        m_mainMenuPanel->m_bounds = windowBounds;
        m_mainMenuPanel->activate();
        m_mainMenuPanel->setActive(true);
    }
    else if (m_screen == 9) {
        // CAREER hub (v2.0.0): credits, upgrades, events.
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_engineView->setDrawFrame(false);
        m_engineView->setBounds(windowBounds);
        m_engineView->setLocalPosition({ 0, 0 });

        m_engineView->setVisible(false);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_stylePanel->setActive(false);
        m_demoPanel->setActive(false);
        m_audioPanel->setActive(false);
        m_specPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_editorPanel->setActive(false);
        m_builderPanel->setActive(false);

        m_careerPanel->m_bounds = windowBounds;
        m_careerPanel->activate();
        m_careerPanel->setActive(true);
    }
    else if (m_screen == 10) {
        // SCRIPT EDITOR (v2.0.0): the career car's script, with the guide.
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_engineView->setDrawFrame(false);
        m_engineView->setBounds(windowBounds);
        m_engineView->setLocalPosition({ 0, 0 });

        m_engineView->setVisible(false);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_stylePanel->setActive(false);
        m_demoPanel->setActive(false);
        m_audioPanel->setActive(false);
        m_specPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_careerPanel->setActive(false);

        m_editorPanel->m_bounds = windowBounds;
        m_editorPanel->activate();
        m_editorPanel->setActive(true);
    }
    else if (m_screen == 11) {
        // ENGINE BUILDER (v2.1.0, career): the value-based engine tuning.
        Bounds windowBounds((float)screenWidth, (float)screenHeight, { 0, (float)screenHeight });
        m_engineView->setDrawFrame(false);
        m_engineView->setBounds(windowBounds);
        m_engineView->setLocalPosition({ 0, 0 });

        m_engineView->setVisible(false);
        m_rightGaugeCluster->setVisible(false);
        m_oscCluster->setVisible(false);
        m_performanceCluster->setVisible(false);
        m_loadSimulationCluster->setVisible(false);
        m_mixerCluster->setVisible(false);
        m_infoCluster->setVisible(false);
        m_loadEngineButton->setActive(false);
        m_keybindsButton->setActive(false);
        m_importThemeButton->setActive(false);
        m_importLayoutButton->setActive(false);
        m_mainMenuButton->setActive(false);
        m_styleButton->setActive(false);
        m_demoButton->setActive(false);
        m_keybindsPanel->setActive(false);
        m_stylePanel->setActive(false);
        m_demoPanel->setActive(false);
        m_audioPanel->setActive(false);
        m_specPanel->setActive(false);
        m_mainMenuPanel->setActive(false);
        m_careerPanel->setActive(false);
        m_editorPanel->setActive(false);

        m_builderPanel->m_bounds = windowBounds;
        m_builderPanel->activate();
        m_builderPanel->setActive(true);
    }

    const float cameraAspectRatio =
        m_engineView->m_bounds.width() / m_engineView->m_bounds.height();
    m_engine.GetDevice()->ResizeRenderTarget(
        m_mainRenderTarget,
        m_engineView->m_bounds.width(),
        m_engineView->m_bounds.height(),
        m_engineView->m_bounds.width(),
        m_engineView->m_bounds.height()
    );
    m_engine.GetDevice()->RepositionRenderTarget(
        m_mainRenderTarget,
        m_engineView->m_bounds.getPosition(Bounds::tl).x,
        screenHeight - m_engineView->m_bounds.getPosition(Bounds::tl).y
    );
    m_shaders.CalculateCamera(
        cameraAspectRatio * m_displayHeight / m_engineView->m_zoom,
        m_displayHeight / m_engineView->m_zoom,
        m_engineView->m_bounds,
        m_screenWidth,
        m_screenHeight,
        m_displayAngle);

    m_geometryGenerator.reset();

    render();

    m_engine.GetDevice()->EditBufferDataRange(
        m_geometryVertexBuffer,
        (char *)m_geometryGenerator.getVertexData(),
        sizeof(dbasic::Vertex) * m_geometryGenerator.getCurrentVertexCount(),
        0);

    m_engine.GetDevice()->EditBufferDataRange(
        m_geometryIndexBuffer,
        (char *)m_geometryGenerator.getIndexData(),
        sizeof(unsigned short) * m_geometryGenerator.getCurrentIndexCount(),
        0);
}

void EngineSimApplication::refreshUserInterface() {
    m_uiManager.destroy();
    m_uiManager.initialize(this);

    m_engineView = m_uiManager.getRoot()->addElement<EngineView>();
    m_rightGaugeCluster = m_uiManager.getRoot()->addElement<RightGaugeCluster>();
    m_oscCluster = m_uiManager.getRoot()->addElement<OscilloscopeCluster>();
    m_performanceCluster = m_uiManager.getRoot()->addElement<PerformanceCluster>();
    m_loadSimulationCluster = m_uiManager.getRoot()->addElement<LoadSimulationCluster>();
    m_mixerCluster = m_uiManager.getRoot()->addElement<MixerCluster>();
    m_infoCluster = m_uiManager.getRoot()->addElement<InfoCluster>();
    m_loadEngineButton = m_uiManager.getRoot()->addElement<LoadEngineButton>();
    m_keybindsButton = m_uiManager.getRoot()->addElement<KeybindsButton>();
    m_importThemeButton = m_uiManager.getRoot()->addElement<ImportThemeButton>();
    m_importLayoutButton = m_uiManager.getRoot()->addElement<ImportLayoutButton>();
    m_styleButton = m_uiManager.getRoot()->addElement<StyleButton>();
    m_demoButton = m_uiManager.getRoot()->addElement<DemoButton>();
    m_keybindsPanel = m_uiManager.getRoot()->addElement<KeybindsPanel>();
    m_stylePanel = m_uiManager.getRoot()->addElement<StylePanel>();
    m_demoPanel = m_uiManager.getRoot()->addElement<DemoPanel>();
    m_audioPanel = m_uiManager.getRoot()->addElement<AudioPanel>();
    m_specPanel = m_uiManager.getRoot()->addElement<SpecPanel>();
    m_mainMenuPanel = m_uiManager.getRoot()->addElement<MainMenuPanel>();
    m_careerPanel = m_uiManager.getRoot()->addElement<CareerPanel>();
    m_editorPanel = m_uiManager.getRoot()->addElement<EditorPanel>();
    m_builderPanel = m_uiManager.getRoot()->addElement<BuilderPanel>();
    m_mainMenuButton = m_uiManager.getRoot()->addElement<MainMenuButton>();

    // v2.2.0: dash quick-jump buttons (AUDIO / ENGINE SPEC / CAREER HUB).
    m_audioButton = m_uiManager.getRoot()->addElement<ScreenButton>();
    m_audioButton->setTarget(ScreenButton::Audio);
    m_specButton = m_uiManager.getRoot()->addElement<ScreenButton>();
    m_specButton->setTarget(ScreenButton::Spec);
    m_hubButton = m_uiManager.getRoot()->addElement<ScreenButton>();
    m_hubButton->setTarget(ScreenButton::CareerHub);
    m_audioButton->setActive(false);
    m_specButton->setActive(false);
    m_hubButton->setActive(false);

    m_infoCluster->setEngine(m_iceEngine);
    m_rightGaugeCluster->m_simulator = m_simulator;
    m_rightGaugeCluster->setEngine(m_iceEngine);
    m_oscCluster->setSimulator(m_simulator);
    if (m_iceEngine != nullptr) {
        m_oscCluster->setDynoMaxRange(units::toRpm(m_iceEngine->getRedline()));
    }
    m_performanceCluster->setSimulator(m_simulator);
    m_loadSimulationCluster->setSimulator(m_simulator);
    m_mixerCluster->setSimulator(m_simulator);
}

void EngineSimApplication::startRecording() {
    m_recording = true;
    m_recordingFile.clear();

#ifdef ATG_ENGINE_SIM_VIDEO_CAPTURE
    atg_dtv::Encoder::VideoSettings settings{};

    // Output: ../workspace/video_capture/engine_sim_video_capture_<date>_<time>.mp4
    // (relative to the working directory, i.e. bin/ -> <game folder>/workspace/).
    // The folder is created when missing (the encoder does not create it).
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path captureDir("../workspace/video_capture");
    fs::create_directories(captureDir, ec);

    char fileName[128];
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::snprintf(fileName, sizeof(fileName),
        "engine_sim_video_capture_%04d%02d%02d_%02d%02d%02d.mp4",
        local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
        local.tm_hour, local.tm_min, local.tm_sec);

    m_recordingFile = (captureDir / fileName).generic_string();
    settings.fname = m_recordingFile;
    settings.inputWidth = m_engine.GetScreenWidth();
    // Even frame size for H.264: an odd screen height gets one extra black
    // row (cleared in recordFrame), see readyToRecord().
    settings.inputHeight = (m_engine.GetScreenHeight() + 1) & ~1;
    settings.width = settings.inputWidth;
    settings.height = settings.inputHeight;
    settings.hardwareEncoding = true;
    settings.inputAlpha = true;
    settings.bitRate = 40000000;

    // Audio: the game's own mono 44.1 kHz output, submitted from process().
    // The audio buffer is written ahead of playback by the latency lead
    // (kept around 0.1 s): delay the track by that much so the sound lines
    // up with the picture.
    const int audioLead = (int)m_audioBuffer.offsetDelta(
        m_audioSource->GetCurrentWritePosition(), m_audioBuffer.m_writePointer);
    settings.audioEnabled = true;
    settings.audioSampleRate = 44100;
    settings.audioBitRate = 192000;
    settings.audioOffsetSamples = (audioLead > 0) ? audioLead : 0;

    m_encoder.run(settings, 2);

    if (m_infoCluster != nullptr) {
        m_infoCluster->setLogMessage(std::string("RECORDING -> ") + fileName);
    }
#endif /* ATG_ENGINE_SIM_VIDEO_CAPTURE */
}

void EngineSimApplication::updateScreenSizeStability() {
    m_screenResolution[m_screenResolutionIndex][0] = m_engine.GetScreenWidth();
    m_screenResolution[m_screenResolutionIndex][1] = m_engine.GetScreenHeight();

    m_screenResolutionIndex = (m_screenResolutionIndex + 1) % ScreenResolutionHistoryLength;
}

bool EngineSimApplication::readyToRecord() {
    const int w = m_screenResolution[0][0];
    const int h = m_screenResolution[0][1];

    if (w <= 0 && h <= 0) return false;

    // H.264 (yuv420p) needs even dimensions. An odd height is fine: the
    // encoder gets height + 1 and the padding row is cleared to black (see
    // recordFrame) - typical windowed clients are even-wide but odd-high
    // (e.g. 1904x1041 for a maximized 1920x1080 window). An odd width can't
    // be padded that way (row stride), so it still can't record.
    if ((w % 2) != 0) return false;

    for (int i = 1; i < ScreenResolutionHistoryLength; ++i) {
        if (m_screenResolution[i][0] != w) return false;
        if (m_screenResolution[i][1] != h) return false;
    }

    return true;
}

void EngineSimApplication::stopRecording() {
    m_recording = false;

#ifdef ATG_ENGINE_SIM_VIDEO_CAPTURE
    m_encoder.commit();
    m_encoder.stop();

    if (m_infoCluster != nullptr && !m_recordingFile.empty()) {
        const atg_dtv::Encoder::Error error = m_encoder.getError();
        if (error == atg_dtv::Encoder::Error::None) {
            const std::string name =
                std::filesystem::path(m_recordingFile).filename().string();
            m_infoCluster->setLogMessage("VIDEO SAVED: " + name);
        }
        else {
            m_infoCluster->setLogMessage(
                "RECORDING FAILED (ENCODER ERROR "
                + std::to_string((int)error) + ")");
        }
    }
    m_recordingFile.clear();
#endif /* ATG_ENGINE_SIM_VIDEO_CAPTURE */
}

void EngineSimApplication::recordFrame() {
#ifdef ATG_ENGINE_SIM_VIDEO_CAPTURE
    if (m_encoder.getError() != atg_dtv::Encoder::Error::None) return;

    atg_dtv::Frame *frame = m_encoder.newFrame(false);
    if (frame == nullptr) {
        // The encoder is behind: drop the frame (the wall-clock timestamps
        // keep the video in real time).
        return;
    }

    m_engine.GetDevice()->ReadRenderTarget(
        m_engine.GetScreenRenderTarget(), frame->m_rgb);

    // Odd window height: the read filled the real rows; clear the encoder's
    // extra padding row at the bottom (see readyToRecord / startRecording).
    const int screenW = m_engine.GetScreenWidth();
    const int screenH = m_engine.GetScreenHeight();
    if ((screenH & 1) != 0) {
        memset(frame->m_rgb + (size_t)screenW * screenH * 4, 0,
            (size_t)screenW * 4);
    }

    m_encoder.submitFrame();
#endif /* ATG_ENGINE_SIM_VIDEO_CAPTURE */
}
