#include "../include/editor_panel.h"

#include "../include/engine_sim_application.h"
#include "../include/ui_utilities.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace {

// v2.2.0: the code text is bigger (was 16 / 20).
const float kFontHeight = 18.0f;
const float kLineHeight = 22.0f;
const float kGutterWidth = 48.0f;

// v2.2.0: the guide text is bigger too (was 11 / 12.5 with 14 px lines).
const float kGuideHeadingFont = 15.0f;
const float kGuideBodyFont = 13.0f;
const float kGuideLineHeight = 17.0f;

// The console font (Silkscreen) has narrow glyphs inside a wide advance; the
// code area draws with RenderMonospaceText at this squeezed advance so the
// letters sit closer together (cursor / click math uses the same width).
const float kSqueeze = 0.80f;

// --- Clipboard (Win32) -------------------------------------------------------
void ClipboardSet(const std::string &text) {
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    const HGLOBAL handle = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
    if (handle != nullptr) {
        void *dst = GlobalLock(handle);
        if (dst != nullptr) {
            memcpy(dst, text.c_str(), text.size() + 1);
            GlobalUnlock(handle);
            SetClipboardData(CF_TEXT, handle);
        }
    }
    CloseClipboard();
}

std::string ClipboardGet() {
    std::string out;
    if (!OpenClipboard(nullptr)) return out;
    const HANDLE handle = GetClipboardData(CF_TEXT);
    if (handle != nullptr) {
        const char *p = (const char *)GlobalLock(handle);
        if (p != nullptr) {
            out = p;
            GlobalUnlock(handle);
        }
    }
    CloseClipboard();
    return out;
}

// --- Tab-completion vocabulary ----------------------------------------------
const char *kVocabulary[] = {
    "import", "public", "private", "node", "input", "output", "alias", "label",
    "function", "true", "false",
    "engine", "crankshaft", "rod_journal", "piston", "piston_parameters",
    "connecting_rod", "connecting_rod_parameters", "cylinder_bank",
    "cylinder_bank_parameters", "cylinder_head", "camshaft",
    "camshaft_parameters", "harmonic_cam_lobe", "ignition_module",
    "ignition_wire", "intake", "exhaust_system", "exhaust_system_parameters",
    "turbocharger", "supercharger", "twincharged", "sequential_turbo",
    "compound_turbo", "nitrous", "water_meth", "fuel", "vehicle",
    "transmission", "main", "set_engine", "set_vehicle", "set_transmission",
    "units", "constants", "impulse_response_library",
    "name", "starter_torque", "starter_speed", "redline", "throttle_gamma",
    "hf_gain", "noise", "jitter", "simulation_frequency",
    "max_turbulence_effect", "max_burning_efficiency",
    "enabled", "max_boost", "spool_start_rpm", "spool_full_rpm", "spool_time",
    "decay_time", "compressor_efficiency", "intercooler_efficiency",
    "twin_scroll", "variable_geometry", "blow_off_valve", "wastegate",
    "boost_controller", "external_wastegate", "type", "boost_start_rpm",
    "boost_full_rpm", "bypass_valve", "bypass_start_rpm", "bypass_full_rpm",
    "primary", "secondary", "low_pressure", "high_pressure", "transition_rpm",
    "bottle_mass", "flow_rate", "cooling", "start_boost", "full_boost",
    "tank_capacity", "spray_rate",
    "units.bar", "units.rpm", "units.sec", "units.kg", "units.L",
    "units.minute", "units.mm", "units.cm", "units.inch", "units.ft",
    "units.lb", "units.lb_ft", "units.deg", "units.g", "units.psi", "units.K",
    "units.Nm", "units.hp", "units.kW", "units.rad",
    "k_carb", "k_28inH2O", "impulse_response", "audio_volume", "volume",
    "plenum_volume"
};

// Words from the script plus the vocabulary that start with 'base' (and are
// longer than it), sorted and de-duplicated. The word at 'excludeStart' (the
// one being completed) is skipped: it may run into following text.
void CollectCompletionCandidates(
    const std::string &text,
    const std::string &base,
    int excludeStart,
    std::vector<std::string> *out)
{
    out->clear();
    if (base.empty()) return;

    std::string cur;
    size_t wordStart = 0;
    const size_t n = text.size();
    for (size_t i = 0; i <= n; ++i) {
        const char c = (i < n) ? text[i] : ' ';
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9') || c == '_' || c == '.')
        {
            if (cur.empty()) wordStart = i;
            cur += c;
        }
        else if (!cur.empty()) {
            if ((int)wordStart != excludeStart
                && cur.size() > base.size()
                && cur.compare(0, base.size(), base) == 0)
            {
                out->push_back(cur);
            }
            cur.clear();
        }
    }

    for (const char *w : kVocabulary) {
        const std::string s(w);
        if (s.size() > base.size() && s.compare(0, base.size(), base) == 0) {
            out->push_back(s);
        }
    }

    std::sort(out->begin(), out->end());
    out->erase(std::unique(out->begin(), out->end()), out->end());
}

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

} // anonymous namespace

EditorPanel::EditorPanel() {
    m_cursor = 0;
    m_scrollLine = 0;
    m_dirty = false;
    m_statusError = false;
    m_guideWrapWidth = 0.0f;
    m_guideScroll = 0;
    m_guideLoaded = false;
}

void EditorPanel::loadGuide() {
    // v2.1.0: the in-depth guide is a markdown file shown next to the code.
    m_guideLoaded = true;
    m_guideSource.clear();
    std::ifstream in(m_app->getAssetPath() + "/script_editor_guide.md", std::ios::binary);
    if (in.is_open()) {
        std::ostringstream ss;
        ss << in.rdbuf();
        m_guideSource = ss.str();
    }
    if (m_guideSource.empty()) {
        m_guideSource = "# GUIDE\n\nThe guide file assets/script_editor_guide.md is missing.";
    }
    m_guideWrapWidth = 0.0f;   // force a re-wrap
    m_guideScroll = 0;
}

void EditorPanel::wrapGuide() {
    m_guideLines.clear();
    m_guideStyles.clear();
    m_guideSectionLines.clear();
    m_guideSectionNames.clear();
    if (m_guideWrapWidth <= 0.0f) return;

    // Measured with the current text font (Roboto while the editor is open).
    dbasic::TextRenderer *tr = m_app->getTextRenderer();

    std::istringstream in(m_guideSource);
    std::string raw;
    while (std::getline(in, raw)) {
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();

        int style = 0;   // 0 = body, 1 = heading, 2 = bullet
        std::string text = raw;
        if (text.compare(0, 2, "# ") == 0) { style = 1; text = text.substr(2); }
        else if (text.compare(0, 3, "## ") == 0) { style = 1; text = text.substr(3); }
        else if (text.compare(0, 2, "- ") == 0) { style = 2; text = " - " + text.substr(2); }

        if (text.empty()) {
            m_guideLines.push_back("");
            m_guideStyles.push_back(0);
            continue;
        }

        const int firstLine = (int)m_guideLines.size();
        const std::string heading = text;
        const float fontH = (style == 1) ? kGuideHeadingFont : kGuideBodyFont;
        std::string line, word;
        auto flushLine = [&]() {
            if (!line.empty()) {
                m_guideLines.push_back(line);
                m_guideStyles.push_back(style);
                line.clear();
            }
        };
        auto pushWord = [&]() {
            if (word.empty()) return;
            const std::string candidate = line.empty() ? word : (line + " " + word);
            if (!line.empty() && tr->CalculateWidth(candidate, fontH) > m_guideWrapWidth) {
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
            if (c == ' ') pushWord();
            else word += c;
        }
        pushWord();
        flushLine();

        // v2.1.1: every '# ' heading starts a section the [<] [>] buttons jump to.
        if (style == 1 && (int)m_guideLines.size() > firstLine) {
            m_guideSectionLines.push_back(firstLine);
            m_guideSectionNames.push_back(heading);
        }
    }
}

void EditorPanel::guideStepSection(int direction) {
    if (m_guideSectionLines.empty()) return;
    int cur = 0;
    for (int i = 0; i < (int)m_guideSectionLines.size(); ++i) {
        if (m_guideSectionLines[i] <= m_guideScroll) cur = i;
    }
    cur += direction;
    if (cur < 0) cur = 0;
    if (cur >= (int)m_guideSectionLines.size()) cur = (int)m_guideSectionLines.size() - 1;
    m_guideScroll = m_guideSectionLines[cur];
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

float EditorPanel::glyphAdvance(char ch) const {
    // The code is drawn in Roboto (v2.1.0), which is proportional: every
    // character has its own advance (Shift * height / fontHeight, the same
    // formula the text renderer uses).
    dbasic::Font *font = m_app->getScriptFont();
    if (font == nullptr) font = m_app->getEngine()->GetConsole()->GetFont();
    if (font == nullptr) return kFontHeight * 0.45f;
    const dbasic::Font::GlyphData *g = font->GetGlyphData((unsigned char)ch);
    if (g == nullptr) return kFontHeight * 0.45f;
    const float w = g->Shift * (kFontHeight / font->GetFontHeight());
    return (w > 0.5f) ? w : kFontHeight * 0.45f;
}

float EditorPanel::charWidth() const {
    return glyphAdvance('M');
}

float EditorPanel::columnX(int line, int col) const {
    // Width of the first 'col' characters of the line.
    const int ls = lineStart(line);
    const int le = lineEnd(line);
    float x = 0.0f;
    for (int i = 0; i < col && ls + i < le; ++i) x += glyphAdvance(m_text[ls + i]);
    return x;
}

int EditorPanel::columnAtX(int line, float x) const {
    const int ls = lineStart(line);
    const int le = lineEnd(line);
    float acc = 0.0f;
    int col = 0;
    while (ls + col < le) {
        const float w = glyphAdvance(m_text[ls + col]);
        if (x < acc + w * 0.5f) break;
        acc += w;
        ++col;
    }
    return col;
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

    // v2.2.0: a freshly loaded text starts with an empty undo history and no
    // find bar open (undo must never step back into the previous file).
    m_undoStack.clear();
    m_redoStack.clear();
    m_undoCoalesce = false;
    m_findActive = false;
    m_findQuery.clear();
    m_selAnchor = -1;
    clearCompletion();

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

// --- v2.2.0: undo / redo ---------------------------------------------------

void EditorPanel::pushUndo(bool coalesce) {
    // A run of single typed characters is one undo step.
    if (coalesce && m_undoCoalesce && !m_undoStack.empty()) return;
    m_undoCoalesce = coalesce;
    m_undoStack.push_back({ m_text, m_cursor });
    if (m_undoStack.size() > 200) m_undoStack.erase(m_undoStack.begin());
    m_redoStack.clear();
}

void EditorPanel::undo() {
    if (m_undoStack.empty()) {
        setStatus("NOTHING TO UNDO", false);
        return;
    }
    m_redoStack.push_back({ m_text, m_cursor });
    const UndoState s = m_undoStack.back();
    m_undoStack.pop_back();
    m_text = s.text;
    m_cursor = s.cursor;
    if (m_cursor > (int)m_text.size()) m_cursor = (int)m_text.size();
    m_selAnchor = -1;
    m_dirty = true;
    m_cursorMoved = true;
    m_undoCoalesce = false;
    clearCompletion();
    setStatus("UNDO", false);
}

void EditorPanel::redo() {
    if (m_redoStack.empty()) {
        setStatus("NOTHING TO REDO", false);
        return;
    }
    m_undoStack.push_back({ m_text, m_cursor });
    const UndoState s = m_redoStack.back();
    m_redoStack.pop_back();
    m_text = s.text;
    m_cursor = s.cursor;
    if (m_cursor > (int)m_text.size()) m_cursor = (int)m_text.size();
    m_selAnchor = -1;
    m_dirty = true;
    m_cursorMoved = true;
    m_undoCoalesce = false;
    clearCompletion();
    setStatus("REDO", false);
}

void EditorPanel::duplicateLine() {
    const int line = lineOf(m_cursor);
    const int ls = lineStart(line);
    const int le = lineEnd(line);
    const int col = m_cursor - ls;
    const std::string copy = "\n" + m_text.substr((size_t)ls, (size_t)(le - ls));

    pushUndo(false);
    m_text.insert((size_t)le, copy);
    m_cursor = le + 1 + col;
    m_dirty = true;
    m_cursorMoved = true;
    clearCompletion();
    setStatus("LINE DUPLICATED", false);
}

// --- v2.2.0: find (Ctrl+F) -------------------------------------------------

void EditorPanel::openFind() {
    m_findActive = true;
    m_findQuery.clear();
    m_findOrigin = m_cursor;
    clearSelection();
    clearCompletion();
    setStatus("FIND: TYPE TO SEARCH - ENTER = NEXT MATCH, ESC = CLOSE", false);
}

void EditorPanel::findNext() {
    if (m_findQuery.empty()) return;

    const int n = (int)m_text.size();
    const int qn = (int)m_findQuery.size();
    if (qn > n) return;

    auto matchesAt = [this, qn](int at) {
        for (int j = 0; j < qn; ++j) {
            const char a = (char)tolower((unsigned char)m_text[(size_t)(at + j)]);
            const char b = (char)tolower((unsigned char)m_findQuery[(size_t)j]);
            if (a != b) return false;
        }
        return true;
    };

    int from = hasSelection() ? selectionMax() : m_cursor;
    if (from >= n - qn + 1) from = 0;   // wrap around

    int found = -1;
    for (int pass = 0; pass < 2 && found < 0; ++pass) {
        const int lo = (pass == 0) ? from : 0;
        const int hi = (pass == 0) ? (n - qn) : (from - 1);
        for (int i = lo; i <= hi; ++i) {
            if (matchesAt(i)) { found = i; break; }
        }
    }

    if (found < 0) {
        clearSelection();
        setStatus("NOT FOUND: " + m_findQuery + " - ESC = CLOSE", true);
        return;
    }

    m_selAnchor = found;
    m_cursor = found + qn;
    m_cursorMoved = true;
    char msg[256];
    snprintf(msg, sizeof(msg), "FIND: %s  - ENTER = NEXT, ESC = CLOSE", m_findQuery.c_str());
    setStatus(msg, false);
}

void EditorPanel::insertText(const std::string &text) {
    if (hasSelection()) deleteSelection();   // pushes its own undo state
    else pushUndo(text.size() == 1 && text[0] != '\n');
    m_text.insert((size_t)m_cursor, text);
    m_cursor += (int)text.size();
    m_dirty = true;
    m_cursorMoved = true;
    clearCompletion();
}

void EditorPanel::moveCursor(int delta) {
    m_cursor += delta;
    if (m_cursor < 0) m_cursor = 0;
    if (m_cursor > (int)m_text.size()) m_cursor = (int)m_text.size();
    m_cursorMoved = true;
    clearCompletion();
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
    m_cursorMoved = true;
    clearCompletion();
}

void EditorPanel::moveHome() {
    m_cursor = lineStart(lineOf(m_cursor));
    m_cursorMoved = true;
    clearCompletion();
}

void EditorPanel::moveEnd() {
    m_cursor = lineEnd(lineOf(m_cursor));
    m_cursorMoved = true;
    clearCompletion();
}

void EditorPanel::deleteSelection() {
    if (!hasSelection()) return;
    pushUndo(false);
    const int a = selectionMin();
    const int b = selectionMax();
    m_text.erase((size_t)a, (size_t)(b - a));
    m_cursor = a;
    m_selAnchor = -1;
    m_dirty = true;
    m_cursorMoved = true;
    clearCompletion();
}

void EditorPanel::copySelection(bool cut) {
    if (!hasSelection()) return;
    const int a = selectionMin();
    const int b = selectionMax();
    ClipboardSet(m_text.substr((size_t)a, (size_t)(b - a)));
    if (cut) deleteSelection();
}

void EditorPanel::pasteClipboard() {
    std::string s = ClipboardGet();
    if (s.empty()) return;

    // Normalize: drop \r, turn tabs into 4 spaces.
    std::string clean;
    clean.reserve(s.size());
    for (char c : s) {
        if (c == '\r') continue;
        if (c == '\t') { clean += "    "; continue; }
        clean += c;
    }
    insertText(clean);
}

void EditorPanel::completeWord() {
    if (hasSelection()) deleteSelection();

    // The word before the cursor: letters, digits, '_' and '.' (units.bar).
    int start = m_cursor;
    while (start > 0) {
        const char c = m_text[start - 1];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9') || c == '_' || c == '.') --start;
        else break;
    }
    const std::string word = m_text.substr((size_t)start, (size_t)(m_cursor - start));
    if (word.empty()) {
        insertText("    ");
        return;
    }

    // Continuing a Tab cycle: the text still starts with the typed prefix.
    std::string base = word;
    const bool cycling = m_completionActive && start == m_completionStart
        && word.compare(0, m_completionBase.size(), m_completionBase) == 0;
    if (cycling) base = m_completionBase;

    std::vector<std::string> candidates;
    CollectCompletionCandidates(m_text, base, start, &candidates);
    if (candidates.empty()) {
        insertText("    ");
        return;
    }

    int index = 0;
    if (cycling) {
        for (int i = 0; i < (int)candidates.size(); ++i) {
            if (candidates[i] == word) {
                index = (i + 1) % (int)candidates.size();
                break;
            }
        }
    }

    const std::string pick = candidates[index];
    pushUndo(false);
    m_text.erase((size_t)start, (size_t)(m_cursor - start));
    m_text.insert((size_t)start, pick);
    m_cursor = start + (int)pick.size();
    m_dirty = true;
    m_cursorMoved = true;

    // Remember the cycle (set after the edit: insertText clears it).
    m_completionActive = true;
    m_completionStart = start;
    m_completionBase = base;
    m_completionIndex = index;

    // Show what Tab just filled in (and Tab again cycles the matches).
    char msg[256];
    snprintf(msg, sizeof(msg), "TAB: %s  (%d/%d)",
        pick.c_str(), index + 1, (int)candidates.size());
    setStatus(msg, false);
}

int EditorPanel::positionFromPoint(const Point &p) const {
    const int visible = visibleLines();
    int rel = (int)((m_codeBounds.top() - 4.0f - p.y) / kLineHeight);
    if (rel < 0) rel = 0;
    if (rel > visible - 1) rel = visible - 1;
    int line = m_scrollLine + rel;
    if (line > lineCount() - 1) line = lineCount() - 1;
    if (line < 0) line = 0;

    const float textLeft = m_codeBounds.left() + 8.0f + kGutterWidth;
    const int col = columnAtX(line, p.x - textLeft);
    return lineStart(line) + col;
}

bool EditorPanel::inButtonArea(const Point &p) const {
    return m_backButton.overlaps(p) || m_applyButton.overlaps(p)
        || m_guideButton.overlaps(p) || m_resetButton.overlaps(p);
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
    // v2.2.1: the keyboard state comes from Raw Input, which reports Ctrl as
    // the GENERIC VK_CONTROL -> ysKey::Code::Control (LeftControl /
    // RightControl are never set). Check all three, or Ctrl+<key> never fires.
    const bool ctrl = engine->IsKeyDown(ysKey::Code::LeftControl)
        || engine->IsKeyDown(ysKey::Code::RightControl)
        || engine->IsKeyDown(ysKey::Code::Control);

    // v2.2.0: while the find bar is open the keyboard types into the query
    // (Enter = next match, Esc = close).
    if (m_findActive) {
        const bool esc = keyRepeat((int)ysKey::Code::Escape,
            engine->IsKeyDown(ysKey::Code::Escape), dt);
        const bool enter = keyRepeat((int)ysKey::Code::Return,
            engine->IsKeyDown(ysKey::Code::Return), dt);
        if (esc) {
            m_findActive = false;
            clearSelection();
            setStatus("FIND CLOSED", false);
        }
        else if (enter) {
            findNext();
        }
        else {
            const std::string before = m_findQuery;
            if (keyRepeat((int)ysKey::Code::Back, engine->IsKeyDown(ysKey::Code::Back), dt)
                && !m_findQuery.empty())
            {
                m_findQuery.pop_back();
            }
            for (int i = 0; i < 26; ++i) {
                const int code = (int)ysKey::Code::A + i;
                if (keyRepeat(code, engine->IsKeyDown((ysKey::Code)code), dt)) {
                    m_findQuery += (char)((shift ? 'A' : 'a') + i);
                }
            }
            struct FindKey { ysKey::Code code; char plain; char shifted; };
            static const FindKey kFindKeys[] = {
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
                { ysKey::Code::OEM_4, '[', '{' },
                { ysKey::Code::OEM_6, ']', '}' }
            };
            for (const FindKey &k : kFindKeys) {
                if (keyRepeat((int)k.code, engine->IsKeyDown(k.code), dt)) {
                    m_findQuery += (shift ? k.shifted : k.plain);
                }
            }
            if (m_findQuery != before) {
                clearSelection();
                m_cursor = m_findOrigin;
                findNext();
            }
        }

        if (m_cursorMoved) {
            ensureCursorVisible();
            m_cursorMoved = false;
        }
        return;
    }

    // --- Ctrl shortcuts: select all / copy / cut / paste / undo / find --------
    if (ctrl) {
        if (keyRepeat((int)ysKey::Code::A, engine->IsKeyDown(ysKey::Code::A), dt)) {
            m_selAnchor = 0;
            m_cursor = (int)m_text.size();
            m_cursorMoved = true;
            clearCompletion();
        }
        if (keyRepeat((int)ysKey::Code::C, engine->IsKeyDown(ysKey::Code::C), dt)) copySelection(false);
        if (keyRepeat((int)ysKey::Code::X, engine->IsKeyDown(ysKey::Code::X), dt)) copySelection(true);
        if (keyRepeat((int)ysKey::Code::V, engine->IsKeyDown(ysKey::Code::V), dt)) pasteClipboard();

        // v2.2.0: undo / redo (Shift+Z = redo), find, duplicate line.
        if (keyRepeat((int)ysKey::Code::Z, engine->IsKeyDown(ysKey::Code::Z), dt)) {
            if (shift) redo();
            else undo();
        }
        if (keyRepeat((int)ysKey::Code::Y, engine->IsKeyDown(ysKey::Code::Y), dt)) redo();
        if (keyRepeat((int)ysKey::Code::F, engine->IsKeyDown(ysKey::Code::F), dt)) openFind();
        if (keyRepeat((int)ysKey::Code::D, engine->IsKeyDown(ysKey::Code::D), dt)) duplicateLine();
    }

    // --- Editing / navigation keys ------------------------------------------
    if (keyRepeat((int)ysKey::Code::Back, engine->IsKeyDown(ysKey::Code::Back), dt)) {
        if (hasSelection()) deleteSelection();
        else if (m_cursor > 0) {
            pushUndo(false);
            m_text.erase((size_t)m_cursor - 1, 1);
            --m_cursor;
            m_dirty = true;
            m_cursorMoved = true;
            clearCompletion();
        }
    }
    if (keyRepeat((int)ysKey::Code::Delete, engine->IsKeyDown(ysKey::Code::Delete), dt)) {
        if (hasSelection()) deleteSelection();
        else if (m_cursor < (int)m_text.size()) {
            pushUndo(false);
            m_text.erase((size_t)m_cursor, 1);
            m_dirty = true;
            m_cursorMoved = true;
            clearCompletion();
        }
    }

    // Shift extends the selection from the anchor; a plain move drops it.
    auto extendAnchor = [this, shift]() {
        if (shift) {
            if (m_selAnchor < 0) m_selAnchor = m_cursor;
        }
        else {
            clearSelection();
        }
    };

    if (keyRepeat((int)ysKey::Code::Left, engine->IsKeyDown(ysKey::Code::Left), dt)) { extendAnchor(); moveCursor(-1); }
    if (keyRepeat((int)ysKey::Code::Right, engine->IsKeyDown(ysKey::Code::Right), dt)) { extendAnchor(); moveCursor(1); }
    if (keyRepeat((int)ysKey::Code::Up, engine->IsKeyDown(ysKey::Code::Up), dt)) { extendAnchor(); moveLine(-1); }
    if (keyRepeat((int)ysKey::Code::Down, engine->IsKeyDown(ysKey::Code::Down), dt)) { extendAnchor(); moveLine(1); }
    if (keyRepeat((int)ysKey::Code::Home, engine->IsKeyDown(ysKey::Code::Home), dt)) { extendAnchor(); moveHome(); }
    if (keyRepeat((int)ysKey::Code::End, engine->IsKeyDown(ysKey::Code::End), dt)) { extendAnchor(); moveEnd(); }
    if (keyRepeat((int)ysKey::Code::PageUp, engine->IsKeyDown(ysKey::Code::PageUp), dt)) { extendAnchor(); moveLine(-visibleLines()); }
    if (keyRepeat((int)ysKey::Code::PageDown, engine->IsKeyDown(ysKey::Code::PageDown), dt)) { extendAnchor(); moveLine(visibleLines()); }

    if (keyRepeat((int)ysKey::Code::Return, engine->IsKeyDown(ysKey::Code::Return), dt)) {
        if (hasSelection()) deleteSelection();
        // Auto-indent: copy the leading whitespace of the current line.
        const int ls = lineStart(lineOf(m_cursor));
        int indentEnd = ls;
        while (indentEnd < (int)m_text.size()
            && (m_text[indentEnd] == ' ' || m_text[indentEnd] == '\t')) ++indentEnd;
        insertText("\n" + m_text.substr((size_t)ls, (size_t)(indentEnd - ls)));
    }
    if (keyRepeat((int)ysKey::Code::Tab, engine->IsKeyDown(ysKey::Code::Tab), dt)) {
        // Tab completes the word before the cursor (Tab again cycles through
        // the matches); with no match it inserts 4 spaces.
        completeWord();
    }

    // --- Printable characters (not while Ctrl is held) ------------------------
    if (!ctrl) {
        // v2.2.0: auto-close brackets and quotes, and skip over a closing
        // bracket that is already right after the caret.
        auto typeChar = [this](char c) {
            const char close = (c == '(') ? ')' : (c == '[') ? ']'
                : (c == '{') ? '}' : (c == '"') ? '"' : '\0';
            if (close != '\0') {
                insertText(std::string(1, c) + close);
                --m_cursor;          // caret between the pair
                m_cursorMoved = true;
                return;
            }
            if ((c == ')' || c == ']' || c == '}' || c == '"')
                && m_cursor < (int)m_text.size() && m_text[(size_t)m_cursor] == c)
            {
                ++m_cursor;          // step over the closing character
                m_cursorMoved = true;
                clearCompletion();
                return;
            }
            insertText(std::string(1, c));
        };

        for (int i = 0; i < 26; ++i) {
            const int code = (int)ysKey::Code::A + i;
            if (keyRepeat(code, engine->IsKeyDown((ysKey::Code)code), dt)) {
                char c = (char)('a' + i);
                if (shift) c = (char)('A' + i);
                typeChar(c);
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
                typeChar(shift ? k.shifted : k.plain);
            }
        }
    }

    // Follow the cursor only when it actually moved: mouse-wheel scrolling
    // stays where the player scrolled to.
    if (m_cursorMoved) {
        ensureCursorVisible();
        m_cursorMoved = false;
    }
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
            std::string("SCRIPT EDITOR  -  editor_car.mr  (SANDBOX)") + (m_dirty ? "  (MODIFIED)" : ""),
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

        const float fh = fontHeight();
        const float textLeft = m_codeBounds.left() + 8.0f + kGutterWidth;
        const float top = m_codeBounds.top() - 4.0f;
        const int visible = visibleLines();
        const int total = lineCount();
        const int cursorLine = lineOf(m_cursor);
        const int cursorCol = m_cursor - lineStart(cursorLine);

        const bool selecting = hasSelection();
        const int selMin = selectionMin();
        const int selMax = selectionMax();

        // Autocomplete preview: the rest of the top completion, drawn dimmed
        // after the cursor (what Tab is about to fill in).
        std::string ghost;
        {
            int wstart = m_cursor;
            while (wstart > 0) {
                const char c = m_text[wstart - 1];
                if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
                    || (c >= '0' && c <= '9') || c == '_' || c == '.') --wstart;
                else break;
            }
            const std::string prefix = m_text.substr((size_t)wstart, (size_t)(m_cursor - wstart));
            if (!prefix.empty()) {
                std::vector<std::string> cands;
                CollectCompletionCandidates(m_text, prefix, wstart, &cands);
                if (!cands.empty()) ghost = cands[0].substr(prefix.size());
            }
        }

        // v2.1.0: the whole editor screen draws in the editor font (set once
        // per frame in renderScene); columnX / glyphAdvance use the same
        // metrics, so the caret and clicks line up.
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

            // Selection highlight (behind the text of this line)
            if (selecting && selMax > ls && selMin <= le) {
                const int c0 = ((selMin > ls) ? selMin : ls) - ls;
                const int c1 = ((selMax < le) ? selMax : le) - ls;
                if (c1 > c0) {
                    const float x0 = textLeft + columnX(line, c0);
                    const float x1 = textLeft + columnX(line, c1);
                    drawBox(Bounds(x0, x1, yBottom + 1.0f, yTop - 1.0f),
                        mix(m_app->getBackgroundColor(), m_app->getHightlight1Color(), 0.32f));
                }
            }

            // Syntax-highlighted tokens
            const std::string text = m_text.substr((size_t)ls, (size_t)(le - ls));
            TokenizeLine(text, &tokens);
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
                const float x = textLeft + columnX(line, t.start);
                const float w = columnX(line, t.start + t.length) - columnX(line, t.start);
                drawAlignedText(text.substr((size_t)t.start, (size_t)t.length),
                    Bounds(x, x + w + 4.0f, yBottom, yTop), fh, Bounds::lm, Bounds::lm);
            }
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getForegroundColor()));

            // Caret: a thin line where you type, over the text. The dimmed
            // autocomplete preview follows it.
            if (line == cursorLine) {
                const float cx = textLeft + columnX(line, cursorCol);
                drawBox(Bounds(cx, cx + 2.5f, yBottom + 1.0f, yTop - 1.0f),
                    m_app->getHightlight1Color());
                if (!ghost.empty()) {
                    m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(
                        mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.45f)));
                    drawAlignedText(ghost,
                        Bounds(cx + 3.0f, m_codeBounds.right(), yBottom, yTop),
                        fh, Bounds::lm, Bounds::lm);
                    m_app->getTextRenderer()->SetColor(
                        ysColor::linearToSrgb(m_app->getForegroundColor()));
                }
            }
        }
    }

    // --- Guide panel: the in-depth .md guide, scrollable (v2.1.0) -------------
    if (m_app->isCareerGuideOn()) {
        drawFrame(m_guideBounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

        if (!m_guideLoaded) loadGuide();

        const Bounds g = m_guideBounds.inset(10.0f);
        const Bounds title = g.verticalSplit(0.94f, 1.0f);

        // v2.1.1: [<] SECTION NAME [>] - jump between the guide's sections.
        m_guidePrevButton = title.horizontalSplit(0.0f, 0.13f).inset(2.0f);
        m_guideNextButton = title.horizontalSplit(0.87f, 1.0f).inset(2.0f);
        drawFrame(m_guidePrevButton, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
        drawCenteredText("<", m_guidePrevButton, m_guidePrevButton.height() * 0.60f, Bounds::center);
        drawFrame(m_guideNextButton, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());
        drawCenteredText(">", m_guideNextButton, m_guideNextButton.height() * 0.60f, Bounds::center);
        {
            int curSection = 0;
            for (int i = 0; i < (int)m_guideSectionLines.size(); ++i) {
                if (m_guideSectionLines[i] <= m_guideScroll) curSection = i;
            }
            if (curSection < (int)m_guideSectionNames.size()) {
                const std::string &name = m_guideSectionNames[curSection];
                const Bounds nameBounds = title.horizontalSplit(0.15f, 0.85f).inset(2.0f);
                float h = nameBounds.height() * 0.55f;
                const float byWidth = nameBounds.width()
                    / (std::fmax(1.0f, (float)name.size()) * 0.68f);
                if (byWidth < h) h = byWidth;
                drawCenteredText(name, nameBounds, std::fmax(8.0f, h), Bounds::center);
            }
        }

        const Bounds body = g.verticalSplit(0.0f, 0.92f);
        const float wrapWidth = body.width() - 4.0f;
        if (wrapWidth != m_guideWrapWidth) {
            m_guideWrapWidth = wrapWidth;
            wrapGuide();
        }

        const float lineH = kGuideLineHeight;
        const int vis = (int)(body.height() / lineH);
        if (m_guideScroll > (int)m_guideLines.size() - vis) m_guideScroll = (int)m_guideLines.size() - vis;
        if (m_guideScroll < 0) m_guideScroll = 0;

        for (int i = 0; i < vis; ++i) {
            const int idx = m_guideScroll + i;
            if (idx >= (int)m_guideLines.size()) break;
            if (m_guideLines[idx].empty()) continue;

            const float yTop = body.top() - i * lineH;
            const Bounds lb(body.left(), body.right(), yTop - lineH, yTop);
            if (m_guideStyles[idx] == 1) {
                m_app->getTextRenderer()->SetColor(
                    ysColor::linearToSrgb(m_app->getHightlight1Color()));
                drawAlignedText(m_guideLines[idx], lb, kGuideHeadingFont, Bounds::lm, Bounds::lm);
                m_app->getTextRenderer()->SetColor(
                    ysColor::linearToSrgb(m_app->getForegroundColor()));
            }
            else if (m_guideStyles[idx] == 2) {
                drawAlignedText(m_guideLines[idx], lb, kGuideBodyFont, Bounds::lm, Bounds::lm);
            }
            else {
                m_app->getTextRenderer()->SetColor(ysColor::linearToSrgb(
                    mix(m_app->getBackgroundColor(), m_app->getForegroundColor(), 0.85f)));
                drawAlignedText(m_guideLines[idx], lb, kGuideBodyFont, Bounds::lm, Bounds::lm);
                m_app->getTextRenderer()->SetColor(
                    ysColor::linearToSrgb(m_app->getForegroundColor()));
            }
        }
    }

    // --- Status line ---------------------------------------------------------
    {
        const Bounds inner = m_bounds.inset(14.0f);
        const Bounds statusBar = inner.verticalSplit(0.06f, 0.115f);
        if (m_findActive) {
            // v2.2.0: the find bar replaces the status line while it is open.
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getHightlight1Color()));
            drawCenteredText("FIND: " + m_findQuery + "_", statusBar,
                statusBar.height() * 0.55f, Bounds::center);
            m_app->getTextRenderer()->SetColor(
                ysColor::linearToSrgb(m_app->getForegroundColor()));
        }
        else if (!m_status.empty()) {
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

void EditorPanel::onMouseDown(const Point &mouseLocal) {
    layout();
    m_suppressClick = false;

    // Top-bar buttons are handled by onMouseClick.
    if (inButtonArea(mouseLocal)) return;
    if (m_app->isCareerGuideOn() && m_guideBounds.overlaps(mouseLocal)) {
        // v2.1.1: press and drag inside the guide to scroll it fast.
        m_guideDragging = true;
        m_guideDragStartY = mouseLocal.y;
        m_guideDragStartScroll = m_guideScroll;
        return;
    }

    if (m_codeBounds.overlaps(mouseLocal)) {
        // Press in the code area: place the cursor, start a selection. With
        // Shift held the old cursor becomes the anchor (Shift+click extends).
        const int pos = positionFromPoint(mouseLocal);
        dbasic::DeltaEngine *engine = m_app->getEngine();
        const bool shift = (engine != nullptr) && engine->IsKeyDown(ysKey::Code::Shift);
        if (!shift) m_selAnchor = pos;
        else if (m_selAnchor < 0) m_selAnchor = m_cursor;
        m_cursor = pos;
        m_dragSelecting = true;
        m_dragMoved = false;
        m_cursorMoved = true;
        clearCompletion();
    }
}

void EditorPanel::onDrag(const Point &p0, const Point &mouse0, const Point &mouse) {
    // v2.1.1: drag inside the guide to scroll it - the content follows the
    // pointer, fast (one line per 4 px).
    if (m_guideDragging) {
        const float dy = worldToLocal(mouse).y - m_guideDragStartY;
        m_guideScroll = m_guideDragStartScroll - (int)(dy / 4.0f);
        if (m_guideScroll < 0) m_guideScroll = 0;
        return;
    }

    if (!m_dragSelecting) return;

    // 'mouse' is in world coordinates: convert to this panel's local space.
    // The anchor stays where the press was, so this selects the dragged range.
    m_cursor = positionFromPoint(worldToLocal(mouse));
    m_dragMoved = true;
    m_cursorMoved = true;
    clearCompletion();
}

void EditorPanel::onMouseUp(const Point &mouseLocal) {
    // A press in the code area is already handled (cursor / selection), so
    // the click that follows must not move the cursor again.
    if (m_dragSelecting) m_suppressClick = true;
    m_dragSelecting = false;
    m_dragMoved = false;
    m_guideDragging = false;
}

void EditorPanel::onMouseClick(const Point &mouseLocal) {
    layout();

    if (m_suppressClick) {
        m_suppressClick = false;
        return;
    }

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

    // Guide panel: the [<] [>] buttons jump between the guide's sections.
    if (m_app->isCareerGuideOn() && m_guideBounds.overlaps(mouseLocal)) {
        if (m_guidePrevButton.overlaps(mouseLocal)) guideStepSection(-1);
        else if (m_guideNextButton.overlaps(mouseLocal)) guideStepSection(1);
    }
}

void EditorPanel::onMouseScroll(int mouseScroll) {
    const int notches = mouseScroll / 120;
    if (notches == 0) return;

    // v2.1.0: the wheel scrolls the guide when the mouse is over it, and the
    // code otherwise.
    int mx = 0, my = 0;
    if (m_app->getEngine() != nullptr) m_app->getEngine()->GetOsMousePos(&mx, &my);
    layout();
    if (m_app->isCareerGuideOn() && m_guideBounds.overlaps(Point((float)mx, (float)my))) {
        m_guideScroll -= notches;
        if (m_guideScroll < 0) m_guideScroll = 0;
        return;
    }

    m_scrollLine -= notches;
    if (m_scrollLine < 0) m_scrollLine = 0;
    if (m_scrollLine > lineCount() - 1) m_scrollLine = lineCount() - 1;
}

void EditorPanel::applyScript() {
    // Deferred: loading the script rebuilds the UI (this panel included).
    // The script editor is the free sandbox (v2.1.0): no upgrade checks.
    m_app->requestEditorApply(m_text);
    setStatus("APPLYING...", false);
}

void EditorPanel::resetScript() {
    m_app->requestEditorReset();
    setStatus("RESETTING...", false);
}
