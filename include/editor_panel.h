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
        virtual void onMouseDown(const Point &mouseLocal) override;
        virtual void onMouseUp(const Point &mouseLocal) override;
        virtual void onDrag(const Point &p0, const Point &mouse0, const Point &mouse) override;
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

        // v2.2.0: true while the Ctrl+F find bar is open (the app lets the
        // editor consume [Esc] instead of leaving the editor).
        bool isFindActive() const { return m_findActive; }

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

        // v2.1.0: the code is drawn in the Roboto script font (proportional):
        // these give the per-character advance and column <-> x conversions.
        float glyphAdvance(char ch) const;
        float columnX(int line, int col) const;
        int columnAtX(int line, float x) const;

        // The in-depth guide: a scrollable .md file shown next to the code.
        void loadGuide();
        void wrapGuide();
        void guideStepSection(int direction);   // [<] [>] jump to the previous / next section

        // Selection (anchor + cursor), editing helpers and Tab completion.
        bool hasSelection() const {
            return m_selAnchor >= 0 && m_selAnchor != m_cursor;
        }
        int selectionMin() const {
            return (m_selAnchor < m_cursor) ? m_selAnchor : m_cursor;
        }
        int selectionMax() const {
            return (m_selAnchor < m_cursor) ? m_cursor : m_selAnchor;
        }
        void clearSelection() { m_selAnchor = -1; }
        void deleteSelection();
        void copySelection(bool cut);
        void pasteClipboard();
        void completeWord();
        void clearCompletion() { m_completionActive = false; }
        int positionFromPoint(const Point &p) const;
        bool inButtonArea(const Point &p) const;

        // v2.2.0: undo / redo (Ctrl+Z / Ctrl+Y), find (Ctrl+F), Ctrl+D duplicate.
        struct UndoState {
            std::string text;
            int cursor;
        };
        std::vector<UndoState> m_undoStack;
        std::vector<UndoState> m_redoStack;
        bool m_undoCoalesce = false;   // merge a run of typed characters
        void pushUndo(bool coalesce);
        void undo();
        void redo();
        void duplicateLine();
        bool m_findActive = false;
        std::string m_findQuery;
        int m_findOrigin = 0;
        void openFind();
        void findNext();

        std::string m_text;
        int m_cursor;
        int m_scrollLine;
        bool m_dirty;

        std::string m_status;
        bool m_statusError;

        int m_selAnchor = -1;
        bool m_dragSelecting = false;
        bool m_dragMoved = false;
        bool m_suppressClick = false;
        bool m_cursorMoved = true;
        bool m_completionActive = false;
        int m_completionStart = 0;
        std::string m_completionBase;
        int m_completionIndex = 0;

        KeyState m_keys[256];

        Bounds m_codeBounds;
        Bounds m_guideBounds;
        Bounds m_applyButton;
        Bounds m_guideButton;
        Bounds m_resetButton;
        Bounds m_backButton;

        std::string m_guideSource;
        std::vector<std::string> m_guideLines;
        std::vector<int> m_guideStyles;
        float m_guideWrapWidth;
        int m_guideScroll;
        bool m_guideLoaded;

        // v2.1.1: guide sections ([<] [>] navigation) and drag scrolling.
        Bounds m_guidePrevButton;
        Bounds m_guideNextButton;
        std::vector<int> m_guideSectionLines;
        std::vector<std::string> m_guideSectionNames;
        bool m_guideDragging = false;
        float m_guideDragStartY = 0.0f;
        int m_guideDragStartScroll = 0;
};

#endif /* ATG_ENGINE_SIM_EDITOR_PANEL_H */