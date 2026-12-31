#ifndef ATG_ENGINE_SIM_ENGINE_SIM_APPLICATION_H
#define ATG_ENGINE_SIM_ENGINE_SIM_APPLICATION_H

#include "geometry_generator.h"
#include "simulator.h"
#include "engine.h"
#include "simulation_object.h"
#include "ui_manager.h"
#include "dynamometer.h"
#include "oscilloscope.h"
#include "audio_buffer.h"
#include "convolution_filter.h"
#include "shaders.h"
#include "engine_view.h"
#include "right_gauge_cluster.h"
#include "cylinder_temperature_gauge.h"
#include "synthesizer.h"
#include "oscilloscope_cluster.h"
#include "performance_cluster.h"
#include "load_simulation_cluster.h"
#include "mixer_cluster.h"
#include "info_cluster.h"
#include "application_settings.h"
#include "ui_math.h"
#include "transmission.h"
#include "load_engine_button.h"
#include "keybinds_button.h"
#include "keybinds_panel.h"
#include "import_theme_button.h"
#include "import_layout_button.h"
#include "style_button.h"
#include "style_panel.h"
#include "audio_panel.h"
#include "spec_panel.h"
#include "main_menu_panel.h"
#include "career_panel.h"
#include "editor_panel.h"
#include "builder_panel.h"
#include "main_menu_button.h"
#include "screen_button.h"
#include "image_renderer.h"

#include <map>

#include "delta.h"
#include "dtv.h"

#include <string>
#include <vector>

// Dashboard elements (v1.6.0): the blocks of the dash screen (screen 0).
// The first seven are the clusters placed by the built-in layout presets;
// the rest are the individual gauges/readouts inside those clusters. Custom
// layout files (assets/layouts/*.layout) can move or hide any of them:
//   element <id> <x> <y> <w> <h>   (fractions of the window, y from bottom)
//   hide <id>
enum class DashElement : int {
    EngineView = 0,
    RightCluster,
    OscCluster,
    PerfCluster,
    LoadCluster,
    MixerCluster,
    InfoCluster,

    // Right gauge cluster
    Tach, Speed, Ignition, Throttle, Manifold, Boost, AirScfm, VolEff,
    Egt, Backpressure, Nitrous, Afr, Fuel,

    // Performance cluster
    PerfFps, PerfRtDt, PerfInvSpeed, PerfLatency, PerfInBuffer, PerfFrequency,

    // Load simulation cluster
    LoadIndicators, LoadClutch, LoadGear, LoadDynoSpeed, LoadTorque, LoadPower,

    // Mixer cluster
    MixerVol, MixerConv, MixerHfGain, MixerLfNoise, MixerHfNoise, MixerLevel,

    Count
};

// Career upgrades (v2.0.0): indices / bit positions in the career save.
// Each one unlocks a part (or a part option) for the in-game script editor.
enum CareerUpgradeId {
    CareerUpTurbo = 0,
    CareerUpSupercharger,
    CareerUpTwinScroll,
    CareerUpVgt,
    CareerUpNitrous,
    CareerUpWaterMeth,
    CareerUpFuels,
    CareerUpTwincharged,
    CareerUpSequential,
    CareerUpCompound,
    CareerUpCount
};

class EngineSimApplication {
    private:
        static std::string s_buildVersion;

    public:
        EngineSimApplication();
        virtual ~EngineSimApplication();

        static std::string getBuildVersion() { return s_buildVersion; }

        void initialize(void *instance, ysContextObject::DeviceAPI api);
        void run();
        void destroy();

        bool loadEngineScriptFile(const std::string &scriptPath);
        void requestEngineLoadDialog();
        void openEngineLoadDialog();
        void loadEngine(Engine *engine, Vehicle *vehicle, Transmission *transmission);

        // IMPORT THEME / IMPORT LAYOUT buttons: pick a file, copy it into
        // assets/themes (assets/layouts) and select it right away.
        void requestThemeImportDialog();
        void requestLayoutImportDialog();
        void openThemeImportDialog();
        void openLayoutImportDialog();
        bool importThemeFile(const std::string &themePath);
        bool importLayoutFile(const std::string &layoutPath);

        // --- v1.7.0: STYLE & DEMOS screens --------------------------------
        // Screens: 4 = STYLE (themes + layouts, replaces the old [F4]/[F5]
        // cycling), 5 = DEMOS (demo engine browser).
        void openStyleScreen();
        void openDemoScreen();
        // Re-scan themes (recompiling when the folder changed), layouts and
        // the demo list; called whenever the STYLE screen is opened.
        void refreshStyleLists();
        // Apply a theme / layout by list index (also saves the name).
        void selectThemeByIndex(int index);
        void selectLayoutByIndex(int index);
        int getThemeCount() const { return (int)m_themes.size(); }
        int getCurrentThemeIndex() const { return m_themeIndex; }
        int getLayoutCount() const;
        int getCurrentLayoutIndex() const { return m_layoutIndex; }
        std::string getLayoutName(int index) const;
        // PNG thumbnail of a custom layout (<stem>.png next to the .layout);
        // nullptr when there is none (or it could not be loaded).
        ysTexture *getLayoutThumbnail(int index);
        // Cluster schematic preview for a layout (fractions, origin bottom-left).
        struct PreviewRect { float x0, y0, x1, y1; };
        void getLayoutPreviewRects(int index, std::vector<PreviewRect> *out) const;
        // Demo engine browser.
        struct DemoEntry {
            std::string name;
            std::string file;
            std::string path;
        };
        const std::vector<DemoEntry> &getDemos() const { return m_demos; }
        void scanDemos();
        bool loadDemoByIndex(int index);
        // Style/demo panels call these on click; the work is deferred to the
        // next frame (selecting a theme rebuilds the UI, including the panel
        // that is currently handling the click).
        void requestThemeSelect(int index) { m_requestedTheme = index; }
        void requestLayoutSelect(int index) { m_requestedLayout = index; }
        void requestDemoLoad(int index) { m_requestedDemo = index; }

        // --- v1.7.0: textured UI images (layout thumbnails) ---------------
        void drawUiImage(ysTexture *texture, float x0, float y0, float x1, float y1, float alpha = 1.0f);

        // --- v1.7.0: per-element accent colours ---------------------------
        // Layout files can set `color <id> 0xRRGGBB`: the element is drawn
        // with that colour instead of the theme foreground (children inherit
        // their cluster's accent unless they have their own).
        bool getDashAccent(DashElement id, ysVector *color) const;
        ysVector resolveDashColor(DashElement id) const;
        void applyDashAccent(DashElement id, UiElement *element) const;
        void setForegroundColor(const ysVector &color) { m_foreground = color; }

        // --- v1.7.0: personal bests (drag strip ghost) + braking test -----
        bool loadPersonalBests();
        void savePersonalBests();

        // Keybinds screen: m_screen == 3, opened by the KEYBINDS button.
        void openKeybindsScreen() { m_screen = 3; }
        void closeKeybindsScreen() { m_screen = 0; }
        // STYLE (4) and DEMOS (5) screens (v1.7.0).
        void closeStyleScreen() { m_screen = 0; }
        void closeDemoScreen() { m_screen = 0; }

        // --- v1.8.0: AUDIO mixer page (screen 6), ENGINE SPEC card (7) ------
        void openAudioScreen() { if (m_audioPanel) m_audioPanel->setSettingsMode(false); m_screen = 6; }
        void closeAudioScreen() { m_screen = 0; }
        // v2.2.0: the main-menu SETTINGS screen reuses the AUDIO panel (mixer
        // rows + FULLSCREEN toggle); it returns to the main menu instead.
        void openSettingsScreen() { if (m_audioPanel) m_audioPanel->setSettingsMode(true); m_screen = 6; }
        void openSpecScreen() { m_screen = 7; }
        void closeSpecScreen() { m_screen = 0; }
        // Audio mixer page rows 0..5: volume, convolution, high-frequency
        // gain, low-frequency noise, high-frequency noise, simulation
        // frequency. Row 6 (the leveler) is a read-only meter.
        static constexpr int AudioTrimRowCount = 6;
        void adjustAudioTrim(int row, int direction);
        // v2.2.0: set a row straight from a normalized 0..1 value (slider drag).
        void setAudioTrimNormalized(int row, double normalized);
        double getAudioTrimNormalized(int row) const;
        std::string getAudioTrimText(int row) const;
        double getAudioLevelerNormalized() const;
        // Engine spec card: read-only label / value rows of the loaded engine.
        struct SpecRow {
            std::string label;
            std::string value;
        };
        void getEngineSpec(std::vector<SpecRow> *rows) const;

        // --- v2.0.0: main menu, career mode, in-game script editor -----------
        // The game starts on the main menu: CREATIVE MODE is the free
        // sandbox (everything unlocked), CAREER MODE starts with a stock car,
        // credits, purchasable upgrades and events (v2.1.0: the value-based
        // ENGINE BUILDER), SCRIPT EDITOR opens the free script sandbox.
        enum class GameMode { Menu = 0, Creative = 1, Career = 2, Editor = 3 };
        static constexpr int ScreenMainMenu = 8;
        static constexpr int ScreenCareer = 9;
        static constexpr int ScreenEditor = 10;    // script editor (main menu)
        static constexpr int ScreenBuilder = 11;   // ENGINE BUILDER (career)

        GameMode getGameMode() const { return m_gameMode; }
        bool isCareer() const { return m_gameMode == GameMode::Career; }
        void enterCreativeMode();
        void enterCareerMode();
        void enterScriptEditor();
        void openMainMenu();
        void openCareerHub() { m_screen = ScreenCareer; }
        void closeSettingsScreen() { if (m_audioPanel) m_audioPanel->setSettingsMode(false); m_screen = ScreenMainMenu; }
        void closeCareerHub() { m_screen = 0; }
        void closeEditor() { m_screen = ScreenMainMenu; }
        void openBuilder();
        void closeBuilder() { m_screen = ScreenCareer; }

        // The script editor draws its code in Roboto (loaded once at startup).
        dbasic::Font *getScriptFont() const { return m_scriptFont; }
        const std::string &getAssetPath() const { return m_assetPath; }

        // Deferred requests: loading a script rebuilds the UI, so the panels
        // must not trigger a load from inside their own click handlers (the
        // work runs on the next frame, like the STYLE / DEMOS selections).
        void requestMode(int mode) { m_requestedMode = mode; }   // 0 = creative, 1 = career, 2 = script editor
        // ENGINE BUILDER (career): validate, load, re-open the builder.
        void requestBuilderApply(const std::string &text) {
            m_requestedBuilderText = text;
            m_requestedBuilderApply = true;
        }
        void requestBuilderReset() { m_requestedBuilderReset = true; }
        // v2.2.0: switch to an owned car (deferred: the load rebuilds the UI).
        void requestCareerCar(int index) { m_requestedCareerCar = index; }
        // SCRIPT EDITOR (sandbox): everything is unlocked, no validation.
        void requestEditorApply(const std::string &text) {
            m_requestedEditorText = text;
            m_requestedEditorApply = true;
        }
        void requestEditorReset() { m_requestedEditorReset = true; }

        // Career wallet / upgrades / events.
        int getCareerCredits() const { return m_careerCredits; }
        int getUpgradeCount() const;
        bool isUpgradeOwned(int index) const {
            return (m_careerUpgrades & (1u << index)) != 0;
        }
        bool isUpgradeAvailable(int index) const;
        struct CareerUpgradeInfo {
            std::string name;
            std::string desc;
            int cost;
            bool owned;
            bool available;
        };
        CareerUpgradeInfo getUpgradeInfo(int index) const;
        bool buyUpgrade(int index);
        int getCareerEventCount() const;
        struct CareerEventInfo {
            std::string name;
            std::string desc;
            int reward;
            bool done;
        };
        CareerEventInfo getCareerEventInfo(int index) const;
        bool isCareerGuideOn() const { return m_careerGuide; }
        void toggleCareerGuide();
        void careerCheckEvents();
        bool careerEventQualified(int index) const;

        // v2.2.0: missions - the TEST DRIVER runs an event's run for you.
        void startCareerMission(int index);
        void careerMissionFinished();
        int getCareerMission() const { return m_careerMission; }

        // v2.2.0: the garage - a second car to buy and switch to.
        int getCareerCarCount() const;
        struct CareerCarInfo {
            std::string name;
            int price;
            bool owned;
            bool current;
        };
        CareerCarInfo getCareerCarInfo(int index) const;
        bool buyCareerCar(int index);
        bool selectCareerCar(int index);
        int getCareerCar() const { return m_careerCar; }
        std::string getCareerCarPrefix() const;   // tune key prefix ("" / "c2.")

        // Script editor (sandbox, opened from the main menu).
        void openEditor();
        std::string getCareerScriptPath() const;
        std::string getCareerStockPath() const;
        std::string getEditorScriptPath() const;
        // Career builder: validates (locked parts!), saves and loads the script.
        bool careerValidateScript(const std::string &text, std::string *message) const;
        bool careerApplyScript(const std::string &text, std::string *message);
        void careerResetScript();
        // Sandbox script editor: no validation, its own copy of the script.
        bool editorApplyScript(const std::string &text, std::string *message);
        void editorResetScript();
        std::string getCareerCarName() const;

        // ENGINE BUILDER values (saved in career.txt as tune.<id>=<value>).
        float getCareerTune(const std::string &id, float defaultValue) const;
        void setCareerTune(const std::string &id, float value);
        void resetCareerTune();
        const std::string &getLoadedEngineScript() const { return m_loadedEngineScript; }
        void updateDiscordStatus();
        void drawGenerated(
                const GeometryGenerator::GeometryIndices &indices,
                int layer = 0);
        void drawGeneratedUi(
                const GeometryGenerator::GeometryIndices &indices,
                int layer = 0);
        void drawGenerated(
                const GeometryGenerator::GeometryIndices &indices,
                int layer,
                dbasic::StageEnableFlags flags);
        void configure(const ApplicationSettings &settings);
        GeometryGenerator *getGeometryGenerator() { return &m_geometryGenerator; }

        Shaders *getShaders() { return &m_shaders; }
        dbasic::TextRenderer *getTextRenderer() { return &m_textRenderer; }

        void createObjects(Engine *engine);
        void destroyObjects();
        dbasic::DeltaEngine *getEngine() { return &m_engine; }

        float pixelsToUnits(float pixels) const;
        float unitsToPixels(float units) const;

        ysVector getBackgroundColor() const { return m_background; }
        ysVector getForegroundColor() const { return m_foreground; }
        ysVector getHightlight1Color() const { return m_highlight1; }
        ysVector getPink() const { return m_pink; }
        ysVector getGreen() const { return m_green; }
        ysVector getYellow() const { return m_yellow; }
        ysVector getRed() const { return m_red; }
        ysVector getOrange() const { return m_orange; }
        ysVector getBlue() const { return m_blue; }

        const SimulationObject::ViewParameters &getViewParameters() const;
        void setViewLayer(int view) { m_viewParameters.Layer0 = view; }

        dbasic::AssetManager *getAssetManager() { return &m_assetManager; }

        int getScreenWidth() const { return m_screenWidth; }
        int getScreenHeight() const { return m_screenHeight; }

        Simulator *getSimulator() { return m_simulator; }
        InfoCluster *getInfoCluster() { return m_infoCluster; }
        ApplicationSettings* getAppSettings() { return &m_applicationSettings; }

    protected:
        bool loadScript();
        void processEngineInput();
        void renderScene();

        void refreshUserInterface();

        // --- Dyno run recorder ---------------------------------------------
        // While the dynometer is engaged a pull is tracked (peaks + a table
        // row every 500 rpm); when the run reaches the redline a report is
        // written next to the loaded engine script as <engine>_dyno.txt.
        struct DynoRunSample {
            double rpm;
            double torque; // Nm
            double power;  // W
            double boost;  // Pa above ambient
        };

        struct DynoRun {
            bool active = false;
            double peakTorque = 0.0;    // Nm
            double peakTorqueRpm = 0.0;
            double peakPower = 0.0;     // W
            double peakPowerRpm = 0.0;
            double peakBoost = 0.0;     // Pa above ambient
            double peakBoostRpm = 0.0;
            double maxRpm = 0.0;
            double settleRemaining = 0.0;
            int nextSampleRpm = 0;
            std::vector<DynoRunSample> samples;
        };

        void startDynoRun();
        void updateDynoRun(double dt);
        void finishDynoRun();
        void cancelDynoRun();
        std::string getEngineScriptPath() const;

        DynoRun m_dynoRun;
        std::string m_loadedEngineScript;

    public:
        // Dyno ghost ([N9]): the previous pull drawn behind the torque/power
        // dyno graph.
        const std::vector<DynoRunSample> &getDynoGhostSamples() const {
            return m_dynoGhostSamples;
        }
        bool isDynoGhostVisible() const { return m_dynoGhostVisible; }

    protected:
        double m_speedSetting = 1.0;
        double m_targetSpeedSetting = 1.0;

        double m_clutchPressure = 1.0;
        double m_targetClutchPressure = 1.0;
        int m_lastMouseWheel = 0;

    protected:
        virtual void initialize();
        virtual void process(float dt);
        virtual void render();

        float m_displayAngle;
        float m_displayHeight;
        int m_gameWindowHeight;
        int m_screenWidth;
        int m_screenHeight;
        
        ApplicationSettings m_applicationSettings;
        dbasic::ShaderSet m_shaderSet;
        Shaders m_shaders;

        dbasic::DeltaEngine m_engine;
        dbasic::AssetManager m_assetManager;

        std::string m_assetPath;

        ysRenderTarget *m_mainRenderTarget;
        ysGPUBuffer *m_geometryVertexBuffer;
        ysGPUBuffer *m_geometryIndexBuffer;

        GeometryGenerator m_geometryGenerator;
        dbasic::TextRenderer m_textRenderer;
        ImageRenderer m_imageRenderer;

        std::vector<SimulationObject *> m_objects;
        Engine *m_iceEngine;
        Vehicle *m_vehicle;
        Transmission *m_transmission;
        Simulator *m_simulator;
        double m_dynoSpeed;
        double m_torque;

        UiManager m_uiManager;
        EngineView *m_engineView;
        RightGaugeCluster *m_rightGaugeCluster;
        OscilloscopeCluster *m_oscCluster;
        CylinderTemperatureGauge *m_temperatureGauge;
        PerformanceCluster *m_performanceCluster;
        LoadSimulationCluster *m_loadSimulationCluster;
        MixerCluster *m_mixerCluster;
        InfoCluster *m_infoCluster;
        LoadEngineButton *m_loadEngineButton;
        KeybindsButton *m_keybindsButton;
        ImportThemeButton *m_importThemeButton;
        ImportLayoutButton *m_importLayoutButton;
        StyleButton *m_styleButton;
        DemoButton *m_demoButton;
        KeybindsPanel *m_keybindsPanel;
        SimulationObject::ViewParameters m_viewParameters;

        // Auto-shift (sequential gearbox mode): toggled with [P]; the
        // transmission script inputs set the starting state / thresholds.
        bool m_autoShift;

        // Exhaust cutout ([O]): open = louder and a bit more free-flowing.
        bool m_exhaustCutout;

        // User convolution amount (the script's `convolution`, adjusted with
        // [X]). The effective amount is scaled down while the cutout is open.
        double m_convolutionUser;
        void applyConvolution();

        // Persisted user settings (settings.cfg in the working directory):
        // the loaded engine plus the audio trims (volume [Z], convolution
        // [X], high-frequency gain [C], low-frequency noise [V], high
        // frequency noise [B]), the simulation frequency [N] and the
        // auto-shift [P] / exhaust cutout [O] toggles. Saved when they
        // change and on exit; restored when the game starts.
        // A saved value < 0 means "not saved": use the script default.
        std::string m_settingsEnginePath;
        std::string m_settingsPath;
        double m_savedVolume;
        double m_savedConvolution;
        double m_savedHfGain;
        double m_savedLfNoise;
        double m_savedHfNoise;
        double m_savedSimFrequency;
        int m_savedAutoShift;      // -1 = not saved, 0 = off, 1 = on
        int m_savedExhaustCutout;  // -1 = not saved, 0 = off, 1 = on
        bool m_settingsDirty;
        void loadSettings();
        void saveSettings();

        // Consequences pack ([J]): knock + overboost cut on/off (saved).
        bool m_consequences = true;
        int m_savedConsequences = -1;   // -1 = not saved
        bool m_wasOverboost = false;
        bool m_wasKnocking = false;

        // Traction control override (0..1; -1 = use the script's value).
        // [Left] / [Right] adjust it, the value is saved in settings.cfg.
        double m_tractionControlUser = -1.0;
        double m_savedTractionControl = -1.0;

        // Intercooler sprayer ([I] toggle).
        bool m_intercoolerSpray = false;

        // --- v1.8.0: live tuning (the old audio-mixer hotkeys freed up) -----
        // [Z] + wheel: turbo / blower whine pitch multiplier (0.50 .. 2.00),
        // saved as `turbo_pitch=`.
        double m_turboPitch = 1.0;
        double m_savedTurboPitch = -1.0;
        // [X] + wheel: live boost trim, scales max_boost (10% .. 120%),
        // saved as `boost_trim=`.
        double m_boostTrim = 1.0;
        double m_savedBoostTrim = -1.0;
        void applyTurboPitch();
        void applyBoostTrim();

        // Test-driver tuning ([C] launch rpm, [V] shift rpm, [B] distance,
        // [N] rolling start speed), saved in settings.cfg.
        double m_driverLaunchRpm = 0.0;    // 0 = auto (55% of the redline)
        double m_driverShiftRpm = 0.0;     // 0 = auto (transmission / 96%)
        int m_driverDistance = 0;          // 0 = 1/4 mile, 1 = 1/2, 2 = 1 mile
        double m_driverRollingKmh = 0.0;   // 0 = standing start
        double m_savedDriverLaunchRpm = -1.0;
        double m_savedDriverShiftRpm = -1.0;
        int m_savedDriverDistance = -1;
        double m_savedDriverRollingKmh = -1.0;
        double m_testDriverStartDistance = 0.0;
        double getDriverDistanceMeters() const;
        void restartDragRun(bool rolling);

        // Theme ([F4]) and layout ([F5]) selection.
        // Themes are compiled from the .mr files in assets/themes (scanned on
        // demand, so custom theme .mr files just need to be dropped in the
        // folder). Layouts are the built-in presets plus any custom
        // assets/layouts/*.layout files.
    public:
        struct ThemeEntry {
            std::string name;
            std::string file;
            ApplicationSettings settings;
        };

    protected:
        std::vector<ThemeEntry> m_themes;
        bool m_themesScanned = false;
        int m_themeIndex = -1;             // -1 = not resolved yet
        std::string m_savedThemeName;

        int m_layoutIndex = 0;
        std::string m_savedLayoutName;

        void cycleDemoEngine(int direction);
        void scanThemes();
        void applyThemeSettings(const ApplicationSettings &settings);
        int matchThemeByColors() const;

        // --- v1.6.0 dashboard element layout ------------------------------
        // (v1.7.0: per-element accent colours + PNG layout thumbnails)
        struct DashElementOverride {
            bool hidden = false;
            bool hasRect = false;
            float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
            bool hasAccent = false;
            ysVector accentColor = ysMath::LoadVector(1.0f, 1.0f, 1.0f, 1.0f);
        };
        struct LayoutOverride {
            int element = 0;   // DashElement
            bool hidden = false;
            bool hasRect = false;
            float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
            bool hasAccent = false;
            int accent = 0;    // 0xRRGGBB
        };
        struct CustomLayout {
            std::string name;
            std::string file;
            std::vector<LayoutOverride> overrides;
            std::string thumbFile;   // <stem>.png in assets/layouts, if present
            ysTexture *thumb = nullptr;
        };
        DashElementOverride m_elementOverrides[(int)DashElement::Count];
        std::vector<CustomLayout> m_customLayouts;
        bool m_customLayoutsScanned = false;
        Bounds m_windowBounds;
        bool m_hasWindowBounds = false;

        // v1.7.0: STYLE / DEMOS screens.
        std::vector<DemoEntry> m_demos;
        std::string m_themeListSignature;
        int m_requestedTheme = -1;
        int m_requestedLayout = -1;
        int m_requestedDemo = -1;
        StylePanel *m_stylePanel;
        DemoPanel *m_demoPanel;
        AudioPanel *m_audioPanel;
        SpecPanel *m_specPanel;
        MainMenuPanel *m_mainMenuPanel;
        CareerPanel *m_careerPanel;
        EditorPanel *m_editorPanel;
        BuilderPanel *m_builderPanel;
        MainMenuButton *m_mainMenuButton;
        ScreenButton *m_audioButton;
        ScreenButton *m_specButton;
        ScreenButton *m_hubButton;
        dbasic::Font *m_scriptFont = nullptr;
        std::map<std::string, float> m_careerTune;

        // --- v2.0.0 career state (saved in career.txt next to settings.cfg) --
        GameMode m_gameMode = GameMode::Menu;
        int m_careerCredits = 1500;
        unsigned int m_careerUpgrades = 0;
        unsigned int m_careerEventsDone = 0;
        bool m_careerGuide = true;
        int m_careerCar = 0;               // v2.2.0: current car (garage)
        unsigned int m_careerCarsOwned = 1;  // v2.2.0: bit per owned car
        int m_careerMission = -1;          // v2.2.0: mission the test driver runs
        int m_careerMissionPrevDistance = 0;
        double m_careerMissionPrevRolling = 0.0;   // v2.2.0: rolling start saved/restored
        std::string getCareerSavePath() const;
        void loadCareer();
        void saveCareer();

        int m_requestedMode = -1;
        int m_requestedCareerCar = -1;
        std::string m_requestedBuilderText;
        bool m_requestedBuilderApply = false;
        bool m_requestedBuilderReset = false;
        std::string m_requestedEditorText;
        bool m_requestedEditorApply = false;
        bool m_requestedEditorReset = false;

        void destroyLayoutThumbnails();

    public:
        // Called by the clusters while they lay out their elements: if the
        // active layout overrides this element it either hides it (false) or
        // replaces *bounds with the override rect (fractions of the window).
        bool resolveDashElement(DashElement id, Bounds *bounds) const;
        // Theme list (STYLE screen).
        const std::vector<ThemeEntry> &getThemes() const { return m_themes; }

    protected:
        void scanLayouts();

        // --- v1.5.0 street pack -------------------------------------------
        // Nitrous: [N6] arms the bottle, hold [N7] to spray.
        bool m_nitrousArmed = false;
        bool m_nitrousWasFiring = false;
        bool m_nitrousEmptyWarned = false;

        // Drag strip timer: starts when the car pulls away from rest and
        // records 0-60 mph, 0-100 km/h, 0-300 km/h, the 1/4 mile, the 1/2
        // mile and the standing mile (ET + trap speed).
        bool m_dragRunActive = false;
        bool m_dragQuarterDone = false;
        bool m_dragHalfDone = false;
        bool m_dragMileDone = false;
        bool m_dragRunRolling = false;   // v1.8.0: started rolling (no PBs)
        double m_dragRunTime = 0.0;
        double m_dragStartDistance = 0.0;
        double m_dragTime60 = -1.0;
        double m_dragTime100 = -1.0;
        double m_dragTime300 = -1.0;
        double m_dragTimeQuarter = -1.0;
        double m_dragTimeHalf = -1.0;
        double m_dragTimeMile = -1.0;
        double m_dragTrapSpeed = 0.0;
        double m_dragTrapHalf = 0.0;
        double m_dragTrapMile = 0.0;
        void updateDragTimer(double dt);
        void writeAccelReport();

        // Test driver ([N8]): automatic launch, shifts (auto-shift) and stop
        // for repeatable acceleration runs.
        bool m_testDriver = false;
        int m_testDriverState = 0; // 0 wait, 1 stage, 2 run, 3 brake
        double m_testDriverTimer = 0.0;
        bool m_testDriverPrevAutoShift = false;
        double m_driverThrottle = 0.0;
        double m_driverClutch = 1.0;
        bool m_driverStarter = false;
        double m_driverBrake = 0.0;
        void updateTestDriver(double dt);

        // Dyno ghost ([N9]): the previous pull drawn behind the torque/power
        // dyno graph (accessors are public, see above).
        std::vector<DynoRunSample> m_dynoGhostSamples;
        bool m_dynoGhostVisible = true;

        // --- v1.7.0: personal bests (drag ghost) & braking test -----------
        // Stored next to the engine script as <engine>_pb.txt.
        double m_pbQuarterTime = -1.0;   // best 1/4 mile ET (s)
        double m_pbQuarterTrap = -1.0;   // trap speed with that run (km/h)
        double m_pbHalfTime = -1.0;      // best 1/2 mile ET (s), v1.8.0
        double m_pbHalfTrap = -1.0;
        double m_pbMileTime = -1.0;      // best standing mile ET (s), v1.8.0
        double m_pbMileTrap = -1.0;
        double m_pbZero300 = -1.0;       // best 0-300 km/h (s), v1.8.0
        double m_pbZeroSixty = -1.0;     // best 0-60 mph (s)
        double m_pbBraking = -1.0;       // shortest 60-0 mph distance (m)

        // 60-0 mph braking test: starts when the speed drops below 60 mph
        // after having been above it, ends at a standstill.
        bool m_brakeTestAbove60 = false;
        bool m_brakingActive = false;
        double m_brakingStartDistance = 0.0;
        double m_brakingStartClock = 0.0;
        double m_brakingDistance = -1.0;   // last result (m)
        double m_brakingTime = -1.0;       // last result (s)
        double m_timerClock = 0.0;         // free-running clock for the tests
        void updateBrakingTest(double dt, double speedMph);
        void writeBrakingReport();

        std::string m_currentScriptPath;
        bool m_engineDialogRequested;
        bool m_themeDialogRequested;
        bool m_layoutDialogRequested;

        bool m_paused;

    protected:
        void startRecording();
        void updateScreenSizeStability();
        bool readyToRecord();
        void stopRecording();
        void recordFrame();
        bool isRecording() const { return m_recording; }

        static constexpr int ScreenResolutionHistoryLength = 5;
        int m_screenResolution[ScreenResolutionHistoryLength][2];
        int m_screenResolutionIndex;
        bool m_recording;

        // Video recording ([Insert], DTV builds): output file of the current
        // recording, "../workspace/video_capture/engine_sim_video_capture_<date>_<time>.mp4"
        // relative to the working directory (bin/).
        std::string m_recordingFile;

        ysVector m_background;
        ysVector m_foreground;
        ysVector m_shadow;
        ysVector m_highlight1;
        ysVector m_highlight2;

        ysVector m_pink;
        ysVector m_orange;
        ysVector m_yellow;
        ysVector m_red;
        ysVector m_green;
        ysVector m_blue;

        ysAudioBuffer *m_outputAudioBuffer;
        AudioBuffer m_audioBuffer;
        ysAudioSource *m_audioSource;

        int m_oscillatorSampleOffset;
        int m_screen;

#ifdef ATG_ENGINE_SIM_VIDEO_CAPTURE
        atg_dtv::Encoder m_encoder;
#endif /* ATG_ENGINE_SIM_VIDEO_CAPTURE */
};

#endif /* ATG_ENGINE_SIM_ENGINE_SIM_APPLICATION_H */
