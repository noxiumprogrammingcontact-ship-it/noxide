#include "document.h"

#include <QFileInfo>
#include <utility>

Document::Document(int id, const QString &filePath, const QString &untitledName, const QString &initialText)
    : m_id(id),
      m_filePath(filePath),
      m_untitledName(untitledName),
      m_text(initialText),
      m_savedText(initialText) {
    m_history.append({initialText, 0, 0, 0});
}

QString Document::title() const {
    return m_filePath.isEmpty() ? m_untitledName : QFileInfo(m_filePath).fileName();
}

bool Document::setText(const QString &text) {
    if (m_text == text)
        return false;
    // A new edit after undoing discards the abandoned redo branch.
    if (m_historyIndex + 1 < m_history.size())
        m_history.resize(m_historyIndex + 1);
    m_text = text;
    m_history.append({m_text, m_cursorPosition, m_selectionStart, m_selectionEnd});
    m_historyIndex = m_history.size() - 1;
    return true;
}

void Document::setCursor(int cursorPosition, int selectionStart, int selectionEnd) {
    const int length = m_text.size();
    cursorPosition = qBound(0, cursorPosition, length);
    selectionStart = qBound(0, selectionStart, length);
    selectionEnd = qBound(0, selectionEnd, length);
    if (selectionStart > selectionEnd)
        std::swap(selectionStart, selectionEnd);
    if (m_cursorPosition == cursorPosition && m_selectionStart == selectionStart
        && m_selectionEnd == selectionEnd)
        return;
    m_cursorPosition = cursorPosition;
    m_selectionStart = selectionStart;
    m_selectionEnd = selectionEnd;
    // Keep the live cursor on the newest snapshot so redo/undo return it to
    // where the edit actually happened, even if cursor signals arrive after
    // the text change signal.
    if (m_historyIndex >= 0 && m_historyIndex < m_history.size()
        && m_history[m_historyIndex].text == m_text) {
        Snapshot &snapshot = m_history[m_historyIndex];
        snapshot.cursorPosition = cursorPosition;
        snapshot.selectionStart = selectionStart;
        snapshot.selectionEnd = selectionEnd;
    }
}

void Document::setScroll(qreal x, qreal y) {
    m_scrollX = x;
    m_scrollY = y;
}

void Document::apply(const Snapshot &snapshot) {
    m_text = snapshot.text;
    m_cursorPosition = snapshot.cursorPosition;
    m_selectionStart = snapshot.selectionStart;
    m_selectionEnd = snapshot.selectionEnd;
}

bool Document::undo() {
    if (!canUndo())
        return false;
    --m_historyIndex;
    apply(m_history[m_historyIndex]);
    return true;
}

bool Document::redo() {
    if (!canRedo())
        return false;
    ++m_historyIndex;
    apply(m_history[m_historyIndex]);
    return true;
}

void Document::markSaved() {
    m_savedText = m_text;
}

bool Document::setFilePath(const QString &path) {
    if (m_filePath == path)
        return false;
    m_filePath = path;
    m_untitledName.clear();
    return true;
}

void Document::restoreState(const QString &text, const QString &savedText, int cursorPosition,
                            int selectionStart, int selectionEnd, qreal scrollX, qreal scrollY) {
    const int length = text.size();
    m_text = text;
    m_savedText = savedText;
    m_cursorPosition = qBound(0, cursorPosition, length);
    m_selectionStart = qBound(0, selectionStart, length);
    m_selectionEnd = qBound(0, selectionEnd, length);
    if (m_selectionStart > m_selectionEnd)
        std::swap(m_selectionStart, m_selectionEnd);
    m_scrollX = qMax<qreal>(0, scrollX);
    m_scrollY = qMax<qreal>(0, scrollY);
    m_history.clear();
    m_history.append({m_text, m_cursorPosition, m_selectionStart, m_selectionEnd});
    m_historyIndex = 0;
}
