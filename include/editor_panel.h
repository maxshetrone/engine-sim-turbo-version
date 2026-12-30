#ifndef ATG_ENGINE_SIM_EDITOR_PANEL_H
#define ATG_ENGINE_SIM_EDITOR_PANEL_H

#include "ui_element.h"

#include <string>
#include <vector>

// SCRIPT EDITOR (m_screen == 10, v2.0.0): edit the career car's engine script
// inside the game, with syntax highlighting. [APPLY & TEST] validates the
// script (parts that are still locked behind an upgrade are rejected), saves
// it and reloads the engine. The GUIDE panel (toggle) lists the unlocked
// parts and inserts ready-made snippets at the cursor.
class EditorPanel : public UiElement {
    public:
        EditorPanel();
        virtual ~EditorPanel();

        virtual void initialize(EngineSimApplication *app) override;
        virtual void update(float dt) override;
        virtual void render() override;
        virtual void onMouseClick(const Point &mouseLocal) override;
        virtual void onMouseScroll(int mouseScroll) override;

        void setActive(bool active);

        // Load a script into the editor buffer (cursor goes to the first
        // "redline:" line inside the engine block).
        void openText(const std::string &text);
        const std::string &getText() const { return m_text; }
        // Result line set by the app after a deferred apply / reset.
        void setResult(const std::string &message, bool error) {
            setStatus(message, error);
        }

        // Keyboard handling while the editor screen is active (called from
        // the app's run loop instead of the game hotkeys).
        void processInput(float dt);

    protected:
        struct KeyState {
            bool wasDown = false;
            float timer = 0.0f;
        };

        void layout();
        void setStatus(const std::string &message, bool error);
        void insertText(const std::string &text);
        void moveCursor(int delta);
        void moveLine(int delta);
        void moveHome();
        void moveEnd();
        int lineOf(int index) const;
        int lineCount() const;
        int lineStart(int line) const;
        int lineEnd(int line) const;
        int visibleLines() const;
        void ensureCursorVisible();
        bool keyRepeat(int keyCode, bool down, float dt);
        void applyScript();
        void resetScript();
        float charWidth() const;
        float fontHeight() const;

        std::string m_text;
        int m_cursor;
        int m_scrollLine;
        bool m_dirty;

        std::string m_status;
        bool m_statusError;

        KeyState m_keys[256];

        Bounds m_codeBounds;
        Bounds m_guideBounds;
        Bounds m_applyButton;
        Bounds m_guideButton;
        Bounds m_resetButton;
        Bounds m_backButton;
        std::vector<Bounds> m_snippetButtons;
};

#endif /* ATG_ENGINE_SIM_EDITOR_PANEL_H */