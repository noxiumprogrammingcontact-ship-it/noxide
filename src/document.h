#pragma once

#include <QString>
#include <QVector>

// One open editor tab. The document owns its text, saved baseline, cursor and
// selection, scroll position, and snapshot undo/redo history, so switching
// tabs never has to reload from disk or throw away unsaved edits.
class Document {
public:
    Document(int id, const QString &filePath, const QString &untitledName, const QString &initialText);

    int id() const { return m_id; }
    const QString &filePath() const { return m_filePath; }
    QString title() const;
    bool isUntitled() const { return m_filePath.isEmpty(); }

    const QString &text() const { return m_text; }
    const QString &savedText() const { return m_savedText; }
    bool dirty() const { return m_text != m_savedText; }

    int cursorPosition() const { return m_cursorPosition; }
    int selectionStart() const { return m_selectionStart; }
    int selectionEnd() const { return m_selectionEnd; }
    qreal scrollX() const { return m_scrollX; }
    qreal scrollY() const { return m_scrollY; }

    bool canUndo() const { return m_historyIndex > 0; }
    bool canRedo() const { return m_historyIndex + 1 < m_history.size(); }

    bool setText(const QString &text);
    void setCursor(int cursorPosition, int selectionStart, int selectionEnd);
    void setScroll(qreal x, qreal y);

    bool undo();
    bool redo();
    void markSaved();
    bool setFilePath(const QString &path);
    const QString &untitledName() const { return m_untitledName; }
    void setUntitledName(const QString &name) { m_untitledName = name; }
    // Used by session restore: installs saved content and view state without
    // creating an undo step or marking an unsaved buffer clean.
    void restoreState(const QString &text, const QString &savedText, int cursorPosition,
                      int selectionStart, int selectionEnd, qreal scrollX, qreal scrollY);

private:
    struct Snapshot {
        QString text;
        int cursorPosition = 0;
        int selectionStart = 0;
        int selectionEnd = 0;
    };

    void apply(const Snapshot &snapshot);

    int m_id = 0;
    QString m_filePath;
    QString m_untitledName;
    QString m_text;
    QString m_savedText;
    int m_cursorPosition = 0;
    int m_selectionStart = 0;
    int m_selectionEnd = 0;
    qreal m_scrollX = 0;
    qreal m_scrollY = 0;
    QVector<Snapshot> m_history;
    int m_historyIndex = 0;
};
