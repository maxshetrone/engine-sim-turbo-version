#include "../include/editor_panel.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

#include <cmath>
#include <cstdio>

namespace {

const float kFontHeight = 16.0f;
const float kLineHeight = 20.0f;
const float kGutterWidth = 44.0f;

enum class TokenClass { Base, Comment, String, Number, Keyword };

struct Token {
    int start;
    int length;
    TokenClass cls;
};

bool IsKeywordWord(const std::string &word) {
    static const char *kWords[] = {
        "import", "public", "private", "node", "input", "output", "alias",
        "label", "function", "engine", "crankshaft", "rod_journal", "piston",
        "connecting_rod", "cylinder_bank", "cylinder_head", "camshaft",
        "ignition_module", "ignition_wire", "intake", "exhaust_system",
        "turbocharger", "supercharger", "twincharged", "sequential_turbo",
        "compound_turbo", "nitrous", "water_meth", "fuel", "vehicle",
        "transmission", "main", "set_engine", "set_vehicle",
        "set_transmission", "true", "false"
    };
    for (const char *w : kWords) {
        if (word == w) return true;
    }
    return false;
}

void TokenizeLine(const std::string &line, std::vector<Token> *out) {
    out->clear();
    const int n = (int)line.size();
    int i = 0;
    while (i < n) {
        const char c = line[i];
        if (c == '/' && i + 1 < n && line[i + 1] == '/') {
            out->push_back({ i, n - i, TokenClass::Comment });
            break;
        }
        if (c == '"') {
            int j = i + 1;
            while (j < n && line[j] != '"') ++j;
            if (j < n) ++j;
            out->push_back({ i, j - i, TokenClass::String });
            i = j;
            continue;
        }
        if (c >= '0' && c <= '9') {
            int j = i;
            while (j < n && ((line[j] >= '0' && line[j] <= '9') || line[j] == '.')) ++j;
            out->push_back({ i, j - i, TokenClass::Number });
            i = j;
            continue;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
            int j = i;
            while (j < n && ((line[j] >= 'a' && line[j] <= 'z')
                || (line[j] >= 'A' && line[j] <= 'Z')
                || (line[j] >= '0' && line[j] <= '9') || line[j] == '_'))
            {
                ++j;
            }
            const std::string word = line.substr(i, j - i);
            out->push_back({ i, j - i, IsKeywordWord(word) ? TokenClass::Keyword : TokenClass::Base });
            i = j;
            continue;
        }
        int j = i + 1;
        while (j < n) {
            const char d = line[j];
            if (d == '/' && j + 1 < n && line[j + 1] == '/') break;
            if (d == '"') break;
            if (d >= '0' && d <= '9') break;
            if ((d >= 'a' && d <= 'z') || (d >= 'A' && d <= 'Z') || d == '_') break;
            ++j;
        }
        out->push_back({ i, j - i, TokenClass::Base });
        i = j;
    }
}

// Ready-made snippets the GUIDE panel can insert at the cursor. Each one is
// gated behind the career upgrade that unlocks the part.
struct SnippetDef {
    const char *name;
    int upgrade;
    const char *text;
};

const SnippetDef kSnippets[] = {
    { "TURBOCHARGER", CareerUpTurbo,
      "        turbocharger: turbocharger(\n"
      "            enabled: true,\n"
      "            max_boost: 0.60 * units.bar,\n"
      "            spool_start_rpm: 2000 * units.rpm,\n"
      "            spool_full_rpm: 5500 * units.rpm,\n"
      "            spool_time: 0.9 * units.sec,\n"
      "            decay_time: 0.6 * units.sec\n"
      "        ),\n" },
    { "SUPERCHARGER", CareerUpSupercharger,
      "        supercharger: supercharger(\n"
      "            enabled: true,\n"
      "            type: \"roots\",\n"
      "            max_boost: 0.50 * units.bar,\n"
      "            boost_start_rpm: 1000 * units.rpm,\n"
      "            boost_full_rpm: 5000 * units.rpm\n"
      "        ),\n" },
    { "TWIN-SCROLL TURBO", CareerUpTwinScroll,
      "        turbocharger: turbocharger(\n"
      "            enabled: true,\n"
      "            twin_scroll: true,\n"
      "            max_boost: 0.70 * units.bar,\n"
      "            spool_start_rpm: 1800 * units.rpm,\n"
      "            spool_full_rpm: 4800 * units.rpm\n"
      "        ),\n" },
    { "VGT TURBO", CareerUpVgt,
      "        turbocharger: turbocharger(\n"
      "            enabled: true,\n"
      "            variable_geometry: true,\n"
      "            max_boost: 0.70 * units.bar,\n"
      "            spool_start_rpm: 1600 * units.rpm,\n"
      "            spool_full_rpm: 4600 * units.rpm\n"
      "        ),\n" },
    { "TWINCHARGED", CareerUpTwincharged,
      "        twincharged: twincharged(\n"
      "            supercharger: supercharger(\n"
      "                enabled: true, type: \"twin-screw\",\n"
      "                max_boost: 0.30 * units.bar,\n"
      "                bypass_valve: 1.0,\n"
      "                bypass_start_rpm: 3000 * units.rpm,\n"
      "                bypass_full_rpm: 4400 * units.rpm\n"
      "            ),\n"
      "            turbocharger: turbocharger(\n"
      "                enabled: true,\n"
      "                max_boost: 0.85 * units.bar,\n"
      "                spool_start_rpm: 1900 * units.rpm,\n"
      "                spool_full_rpm: 4600 * units.rpm\n"
      "            )\n"
      "        ),\n" },
    { "SEQUENTIAL TURBOS", CareerUpSequential,
      "        sequential_turbo: sequential_turbo(\n"
      "            primary: turbocharger(\n"
      "                enabled: true,\n"
      "                max_boost: 0.40 * units.bar,\n"
      "                spool_start_rpm: 1100 * units.rpm,\n"
      "                spool_full_rpm: 3200 * units.rpm\n"
      "            ),\n"
      "            secondary: turbocharger(\n"
      "                enabled: true,\n"
      "                max_boost: 0.70 * units.bar,\n"
      "                spool_start_rpm: 2800 * units.rpm,\n"
      "                spool_full_rpm: 5800 * units.rpm\n"
      "            ),\n"
      "            transition_rpm: 4600 * units.rpm\n"
      "        ),\n" },
    { "COMPOUND TURBOS", CareerUpCompound,
      "        compound_turbo: compound_turbo(\n"
      "            low_pressure: turbocharger(\n"
      "                enabled: true,\n"
      "                max_boost: 0.45 * units.bar,\n"
      "                spool_start_rpm: 1400 * units.rpm,\n"
      "                spool_full_rpm: 4000 * units.rpm\n"
      "            ),\n"
      "            high_pressure: turbocharger(\n"
      "                enabled: true,\n"
      "                max_boost: 0.50 * units.bar,\n"
      "                spool_start_rpm: 2200 * units.rpm,\n"
      "                spool_full_rpm: 6200 * units.rpm\n"
      "            )\n"
      "        ),\n" },
    { "NITROUS", CareerUpNitrous,
      "        nitrous: nitrous(\n"
      "            bottle_mass: 2.0 * units.kg,\n"
      "            flow_rate: 0.02,\n"
      "            cooling: 25.0\n"
      "        ),\n" },
    { "WATER-METH", CareerUpWaterMeth,
      "        water_meth: water_meth(\n"
      "            enabled: true,\n"
      "            start_boost: 0.40 * units.bar,\n"
      "            full_boost: 0.80 * units.bar,\n"
      "            cooling: 35.0,\n"
      "            tank_capacity: 4.0 * units.L,\n"
      "            spray_rate: 0.25 * units.L / units.minute\n"
      "        ),\n" }
};

const int kSnippetCount = (int)(sizeof(kSnippets) / sizeof(kSnippets[0]));

} // anonymous namespace

EditorPanel::EditorPanel() {
    m_cursor = 0;
    m_scrollLine = 0;
    m_dirty = false;
    m_statusError = false;
}

EditorPanel::~EditorPanel() {
    /* void */
}

void EditorPanel::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);
}

void EditorPanel::update(float dt) {
    // Mirror the bounds for the hover hit-test (see StylePanel::update).
    m_mouseBounds = m_bounds;
    UiElement::update(dt);
}

void EditorPanel::setActive(bool active) {
    setVisible(active);
    m_checkMouse = active;
}

float EditorPanel::fontHeight() const {
    return kFontHeight;
}

float EditorPanel::charWidth() const {
    // The console font is fixed width: measure the advance of 'M' the same
    // way the text renderer does (Shift * height / fontHeight).
    dbasic::Font *font = m_app->getEngine()->GetConsole()->GetFont();
    if (font == nullptr) return kFontHeight * 0.68f;
    const dbasic::Font::GlyphData *glyph = font->GetGlyphData('M');
    if (glyph == nullptr) return kFontHeight * 0.68f;
    const float scale = kFontHeight / font->GetFontHeight();
    const float w = glyph->Shift * scale;
    return (w > 1.0f) ? w : kFontHeight * 0.68f;
}

void EditorPanel::layout() {
    const Bounds inner = m_bounds.inset(14.0f);
    const Bounds topBar = inner.verticalSplit(0.94f, 1.0f);

    m_backButton = topBar.horizontalSplit(0.905f, 1.0f).inset(4.0f);
    m_resetButton = topBar.horizontalSplit(0.775f, 0.90f).inset(4.0f);
    m_guideButton = topBar.horizontalSplit(0.62f, 0.77f).inset(4.0f);
    m_applyButton = topBar.horizontalSplit(0.43f, 0.615f).inset(4.0f);

    // The status strip sits above the bottom edge: a windowed 1080p window's
    // lowest pixels hide behind the taskbar.
    const Bounds body = inner.verticalSplit(0.125f, 0.935f);
    if (m_app->isCareerGuideOn()) {
        m_codeBounds = body.horizontalSplit(0.0f, 0.70f).inset(4.0f);
        m_guideBounds = body.horizontalSplit(0.705f, 1.0f).inset(4.0f);
    }
    else {
        m_codeBounds = body.inset(4.0f);
        m_guideBounds = Bounds(0.0f, 0.0f, 0.0f, 0.0f);
    }
}

int EditorPanel::visibleLines() const {
    const float h = m_codeBounds.height() - 8.0f;
    const int n = (int)(h / kLineHeight);
    return (n > 1) ? n : 1;
}

void EditorPanel::setStatus(const std::string &message, bool error) {
    m_status = message;
    m_statusError = error;
}

void EditorPanel::openText(const std::string &text) {
    m_text = text;
    m_cursor = 0;
    m_scrollLine = 0;
    m_dirty = false;
    m_status.clear();
    m_statusError = false;
    for (int i = 0; i < 256; ++i) m_keys[i] = KeyState();

    // Start the cursor at the "redline:" line inside the engine block - the
    // spot where new parts are added.
    const size_t pos = m_text.find("redline:");
    if (pos != std::string::npos) {
        m_cursor = (int)pos;
        m_scrollLine = lineOf(m_cursor) - 6;
        if (m_scrollLine < 0) m_scrollLine = 0;
    }
}

int EditorPanel::lineOf(int index) const {
    int line = 0;
    const int n = (int)m_text.size();
    for (int i = 0; i < index && i < n; ++i) {
        if (m_text[i] == '\n') ++line;
    }
    return line;
}

int EditorPanel::lineCount() const {
    int n = 1;
    for (char c : m_text) {
        if (c == '\n') ++n;
    }
    return n;
}

int EditorPanel::lineStart(int line) const {
    int l = 0;
    const int n = (int)m_text.size();
    int i = 0;
    for (; i < n; ++i) {
        if (l == line) break;
        if (m_text[i] == '\n') ++l;
    }
    return i;
}

int EditorPanel::lineEnd(int line) const {
    int i = lineStart(line);
    const int n = (int)m_text.size();
    while (i < n && m_text[i] != '\n') ++i;
    return i;
}

void EditorPanel::ensureCursorVisible() {
    const int line = lineOf(m_cursor);
    const int visible = visibleLines();
    if (line < m_scrollLine) m_scrollLine = line;
    if (line >= m_scrollLine + visible) m_scrollLine = line - visible + 1;
    if (m_scrollLine < 0) m_scrollLine = 0;
    if (m_scrollLine > lineCount() - 1) m_scrollLine = lineCount() - 1;
}

void EditorPanel::insertText(const std::string &text) {
    m_text.insert((size_t)m_cursor, text);
    m_cursor += (int)text.size();
    m_dirty = true;
}

void EditorPanel::moveCursor(int delta) {
    m_cursor += delta;
    if (m_cursor < 0) m_cursor = 0;
    if (m_cursor > (int)m_text.size()) m_cursor = (int)m_text.size();
}

void EditorPanel::moveLine(int delta) {
    const int line = lineOf(m_cursor);
    const int start = lineStart(line);
    const int col = m_cursor - start;
    int target = line + delta;
    if (target < 0) target = 0;
    if (target > lineCount() - 1) target = lineCount() - 1;
    const int ts = lineStart(target);
    const int te = lineEnd(target);
    m_cursor = ts + ((col < te - ts) ? col : (te - ts));
}

void EditorPanel::moveHome() {
    m_cursor = lineStart(lineOf(m_cursor));
}

void EditorPanel::moveEnd() {
    m_cursor = lineEnd(lineOf(m_cursor));
}

bool EditorPanel::keyRepeat(int keyCode, bool down, float dt) {
    if (keyCode < 0 || keyCode >= 256) return false;
    KeyState &s = m_keys[keyCode];
    bool fire = false;
    if (down && !s.wasDown) {
        fire = true;
        s.timer = 0.45f;
    }
    else if (down) {
        s.timer -= dt;
        if (s.timer <= 0.0f) {
            fire = true;
            s.timer = 0.035f;
        }
    }
    s.wasDown = down;
    return fire;
}

void EditorPanel::processInput(float dt) {
    if (!isVisible()) return;
    dbasic::DeltaEngine *engine = m_app->getEngine();
    if (engine == nullptr) return;

    layout();

    const bool shift = engine->IsKeyDown(ysKey::Code::Shift);

    // --- Editing / navigation keys ------------------------------------------
    if (keyRepeat((int)ysKey::Code::Back, engine->IsKeyDown(ysKey::Code::Back), dt)) {
        if (m_cursor > 0) {
            m_text.erase((size_t)m_cursor - 1, 1);
            --m_cursor;
            m_dirty = true;
        }
    }
    if (keyRepeat((int)ysKey::Code::Delete, engine->IsKeyDown(ysKey::Code::Delete), dt)) {
        if (m_cursor < (int)m_text.size()) {
            m_text.erase((size_t)m_cursor, 1);
            m_dirty = true;
        }
    }
    if (keyRepeat((int)ysKey::Code::Left, engine->IsKeyDown(ysKey::Code::Left), dt)) moveCursor(-1);
    if (keyRepeat((int)ysKey::Code::Right, engine->IsKeyDown(ysKey::Code::Right), dt)) moveCursor(1);
    if (keyRepeat((int)ysKey::Code::Up, engine->IsKeyDown(ysKey::Code::Up), dt)) moveLine(-1);
    if (keyRepeat((int)ysKey::Code::Down, engine->IsKeyDown(ysKey::Code::Down), dt)) moveLine(1);
    if (keyRepeat((int)ysKey::Code::Home, engine->IsKeyDown(ysKey::Code::Home), dt)) moveHome();
    if (keyRepeat((int)ysKey::Code::End, engine->IsKeyDown(ysKey::Code::End), dt)) moveEnd();
    if (keyRepeat((int)ysKey::Code::PageUp, engine->IsKeyDown(ysKey::Code::PageUp), dt)) moveLine(-visibleLines());
    if (keyRepeat((int)ysKey::Code::PageDown, engine->IsKeyDown(ysKey::Code::PageDown), dt)) moveLine(visibleLines());

    if (keyRepeat((int)ysKey::Code::Return, engine->IsKeyDown(ysKey::Code::Return), dt)) {
        // Auto-indent: copy the leading whitespace of the current line.
        const int ls = lineStart(lineOf(m_cursor));
        int indentEnd = ls;
        while (indentEnd < (int)m_text.size()
            && (m_text[indentEnd] == ' ' || m_text[indentEnd] == '\t')) ++indentEnd;
        insertText("\n" + m_text.substr((size_t)ls, (size_t)(indentEnd - ls)));
    }
    if (keyRepeat((int)ysKey::Code::Tab, engine->IsKeyDown(ysKey::Code::Tab), dt)) {
        insertText("    ");
    }

    // --- Printable characters ------------------------------------------------
    for (int i = 0; i < 26; ++i) {
        const int code = (int)ysKey::Code::A + i;
        if (keyRepeat(code, engine->IsKeyDown((ysKey::Code)code), dt)) {
            char c = (char)('a' + i);
            if (shift) c = (char)('A' + i);
            insertText(std::string(1, c));
        }
    }

    struct CharKey { ysKey::Code code; char plain; char shifted; };
    static const CharKey kCharKeys[] = {
        { ysKey::Code::N0, '0', ')' }, { ysKey::Code::N1, '1', '!' },
        { ysKey::Code::N2, '2', '@' }, { ysKey::Code::N3, '3', '#' },
        { ysKey::Code::N4, '4', '$' }, { ysKey::Code::N5, '5', '%' },
        { ysKey::Code::N6, '6', '^' }, { ysKey::Code::N7, '7', '&' },
        { ysKey::Code::N8, '8', '*' }, { ysKey::Code::N9, '9', '(' },
        { ysKey::Code::Space, ' ', ' ' },
        { ysKey::Code::OEM_Comma, ',', '<' },
        { ysKey::Code::OEM_Period, '.', '>' },
        { ysKey::Code::OEM_Minus, '-', '_' },
        { ysKey::Code::OEM_Plus, '=', '+' },
        { ysKey::Code::OEM_1, ';', ':' },
        { ysKey::Code::OEM_2, '/', '?' },
        { ysKey::Code::OEM_7, '\'', '"' },
        { ysKey::Code::OEM_4, '[', '{' },
        { ysKey::Code::OEM_6, ']', '}' },
        { ysKey::Code::Multiply, '*', '*' },
        { ysKey::Code::Add, '+', '+' },
        { ysKey::Code::Subtract, '-', '-' },
        { ysKey::Code::Divide, '/', '/' },
        { ysKey::Code::Decimal, '.', '.' }
    };
    for (const CharKey &k : kCharKeys) {
        if (keyRepeat((int)k.code, engine->IsKeyDown(k.code), dt)) {
            insertText(std::string(1, shift ? k.shifted : k.plain));
        }
    }

    ensureCursorVisible();
}

void EditorPanel::render() {
    drawFrame(m_bounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
    layout();

    // --- Top bar: title + buttons -------------------------------------------
    {
        const Bounds inner = m_bounds.inset(14.0f);
        const Bounds topBar = inner.verticalSplit(0.94f, 1.0f);
        const float fh = topBar.height() * 0.42f;

        drawAlignedText(
            std::string("SCRIPT EDITOR  -  career_car.mr") + (m_dirty ? "  (MODIFIED)" : ""),
            topBar.horizontalSplit(0.0f, 0.42f).inset(6.0f), fh, Bounds::lm, Bounds::lm);

        auto button = [this, fh](const Bounds &b, const std::string &label) {
            drawFrame(b, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
            drawCenteredText(label, b, fh * 0.85f, Bounds::center);
        };
        button(m_applyButton, "APPLY & TEST");
        button(m_guideButton, m_app->isCareerGuideOn() ? "GUIDE: ON" : "GUIDE: OFF");
        button(m_resetButton, "RESET");
        button(m_backButton, "BACK");
    }

    // --- Code area -----------------------------------------------------------
    {
        drawFrame(m_codeBounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

        const float cw = charWidth();
        const float fh = fontHeight();
        const float textLeft = m_codeBounds.left() + 8.0f + kGutterWidth;
        const float top = m_codeBounds.top() - 4.0f;
        const int visible = visibleLines();
        const int total = lineCount();
        const int cursorLine = lineOf(m_cursor);
        const int cursorCol = m_cursor - lineStart(cursorLine);

        std::vector<Token> tokens;
        for (int i = 0; i < visible; ++i) {
            const int line = m_scrollLine + i;
            if (line >= total) break;
            const int ls = lineStart(line);
            const int le = lineEnd(line);
            const float yTop = top - i * kLineHeight;
            const float yBottom = yTop - kLineHeight;

            // Line number
            char num[16];
            snprintf(num, sizeof(num), "%d", line + 1);
            drawAlignedText(num,
                Bounds(m_codeBounds.left() + 4.0f,
                    m_codeBounds.left() + 8.0f + kGutterWidth - 4.0f, yBottom, yTop),
                fh * 0.85f, Bounds::rm, Bounds::rm);

            // Cursor (drawn behind the text of this line)
            if (line == cursorLine) {
                const float cx = textLeft + cursorCol * cw;
                drawBox(Bounds(cx, cx + cw, yBottom + 1.0f, yTop - 1.0f),
                    mix(m_app->getBackgroundColor(), m_app->getHightlight1Color(), 0.55f));
            }

            // Syntax-highlighted tokens
            const std::string text = m_text.substr((size_t)ls, (size_t)(le - ls));
            TokenizeLine(text, &tokens);
            float x = textLeft;
            for (const Token &t : tokens) {
                ysVector color = m_app->getForegroundColor();
                switch (t.cls) {
                    case TokenClass::Comment:
                        color = mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.45f);
                        break;
                    case TokenClass::String: color = m_app->getGreen(); break;
                    case TokenClass::Number: color = m_app->getYellow(); break;
                    case TokenClass::Keyword: color = m_app->getHightlight1Color(); break;
                    default: break;
                }
                m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(color));
                const std::string run = text.substr((size_t)t.start, (size_t)t.length);
                drawAlignedText(run,
                    Bounds(x, x + t.length * cw + 4.0f, yBottom, yTop),
                    fh, Bounds::lm, Bounds::lm);
                x += t.length * cw;
            }
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getForegroundColor()));
        }
    }

    // --- Guide panel ---------------------------------------------------------
    if (m_app->isCareerGuideOn()) {
        drawFrame(m_guideBounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

        const Bounds g = m_guideBounds.inset(10.0f);
        const Bounds title = g.verticalSplit(0.93f, 1.0f);
        drawCenteredText("GUIDE", title, title.height() * 0.55f);

        auto fitText = [this](const std::string &text, const Bounds &b, float maxFraction) {
            float h = b.height() * maxFraction;
            const float byWidth = b.width()
                / (std::fmax(1.0f, (float)text.size()) * 0.68f);
            if (byWidth < h) h = byWidth;
            drawCenteredText(text, b, std::fmax(8.0f, h), Bounds::center);
        };

        const Bounds hint = g.verticalSplit(0.85f, 0.925f);
        fitText("PUT NEW PARTS INSIDE engine engine( ... )",
            hint.verticalSplit(0.5f, 1.0f), 0.62f);
        fitText("CLICK A PART TO INSERT IT AT THE CURSOR",
            hint.verticalSplit(0.0f, 0.5f), 0.62f);

        m_snippetButtons.clear();
        const Bounds list = g.verticalSplit(0.32f, 0.84f);
        const float step = 1.0f / (float)kSnippetCount;
        for (int i = 0; i < kSnippetCount; ++i) {
            const Bounds row = list.verticalSplit(1.0f - (i + 1) * step, 1.0f - i * step).inset(3.0f);
            m_snippetButtons.push_back(row);

            const bool owned = m_app->isUpgradeOwned(kSnippets[i].upgrade);
            const ysVector border = owned
                ? m_app->getForegroundColor()
                : mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.25f);
            drawFrame(row, 1.0f, border, m_app->getBackgroundColor());

            const float fh = row.height() * 0.42f;
            drawAlignedText(kSnippets[i].name,
                row.horizontalSplit(0.0f, 0.70f).inset(6.0f), fh, Bounds::lm, Bounds::lm);
            if (owned) {
                drawAlignedText("INSERT", row.horizontalSplit(0.70f, 1.0f).inset(6.0f),
                    fh * 0.8f, Bounds::rm, Bounds::rm);
            }
            else {
                m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(
                    mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.45f)));
                drawAlignedText("LOCKED", row.horizontalSplit(0.70f, 1.0f).inset(6.0f),
                    fh * 0.8f, Bounds::rm, Bounds::rm);
                m_app->getTextRenderer()->SetColor(
                    ysColor::linearToSrgb(m_app->getForegroundColor()));
            }
        }

        const Bounds footer = g.verticalSplit(0.0f, 0.30f);
        fitText("LOCKED PARTS ARE BOUGHT IN THE CAREER GARAGE",
            footer.verticalSplit(0.64f, 1.0f), 0.5f);
        fitText("E85 / RACE FUELS: REPLACE fuel(...) WITH e85_fuel()",
            footer.verticalSplit(0.32f, 0.64f), 0.5f);
        fitText("WHEEL: SCROLL   CLICK: PLACE CURSOR",
            footer.verticalSplit(0.0f, 0.32f), 0.5f);
    }

    // --- Status line ---------------------------------------------------------
    {
        const Bounds inner = m_bounds.inset(14.0f);
        const Bounds statusBar = inner.verticalSplit(0.06f, 0.115f);
        if (!m_status.empty()) {
            if (m_statusError) {
                m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(m_app->getRed()));
            }
            drawCenteredText(m_status, statusBar, statusBar.height() * 0.55f, Bounds::center);
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getForegroundColor()));
        }
    }

    UiElement::render();
}

void EditorPanel::onMouseClick(const Point &mouseLocal) {
    layout();

    if (m_backButton.overlaps(mouseLocal)) {
        m_app->closeEditor();
        return;
    }
    if (m_applyButton.overlaps(mouseLocal)) {
        applyScript();
        return;
    }
    if (m_guideButton.overlaps(mouseLocal)) {
        m_app->toggleCareerGuide();
        return;
    }
    if (m_resetButton.overlaps(mouseLocal)) {
        resetScript();
        return;
    }

    if (m_app->isCareerGuideOn() && m_guideBounds.overlaps(mouseLocal)) {
        for (int i = 0; i < (int)m_snippetButtons.size() && i < kSnippetCount; ++i) {
            if (!m_snippetButtons[i].overlaps(mouseLocal)) continue;
            if (m_app->isUpgradeOwned(kSnippets[i].upgrade)) {
                insertText(kSnippets[i].text);
                setStatus(std::string("INSERTED: ") + kSnippets[i].name, false);
                ensureCursorVisible();
            }
            else {
                setStatus(std::string("LOCKED: ") + kSnippets[i].name
                    + " - BUY THE UPGRADE IN THE CAREER GARAGE", true);
            }
            return;
        }
        return;
    }

    // Click in the code area: place the cursor.
    if (m_codeBounds.overlaps(mouseLocal)) {
        const int rel = (int)((m_codeBounds.top() - 4.0f - mouseLocal.y) / kLineHeight);
        int line = m_scrollLine + ((rel < 0) ? 0 : rel);
        if (line > lineCount() - 1) line = lineCount() - 1;
        if (line < 0) line = 0;
        const float textLeft = m_codeBounds.left() + 8.0f + kGutterWidth;
        int col = (int)((mouseLocal.x - textLeft) / charWidth() + 0.5f);
        if (col < 0) col = 0;
        const int start = lineStart(line);
        const int end = lineEnd(line);
        if (col > end - start) col = end - start;
        m_cursor = start + col;
    }
}

void EditorPanel::onMouseScroll(int mouseScroll) {
    const int notches = mouseScroll / 120;
    if (notches == 0) return;
    m_scrollLine -= notches;
    if (m_scrollLine < 0) m_scrollLine = 0;
    if (m_scrollLine > lineCount() - 1) m_scrollLine = lineCount() - 1;
}

void EditorPanel::applyScript() {
    // Deferred: loading the script rebuilds the UI (this panel included).
    m_app->requestScriptApply(m_text);
    setStatus("APPLYING...", false);
}

void EditorPanel::resetScript() {
    m_app->requestScriptReset();
    setStatus("RESETTING...", false);
}