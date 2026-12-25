#pragma once

#include "document.h"

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QStringList>
#include <QVariantList>
#include <QVector>

class QSyntaxHighlighter;

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString currentFile READ currentFile NOTIFY currentFileChanged)
    Q_PROPERTY(QString editorText READ editorText NOTIFY editorTextChanged)
    Q_PROPERTY(QStringList projectFiles READ projectFiles NOTIFY projectFilesChanged)
    Q_PROPERTY(QStringList openFiles READ openFiles NOTIFY openFilesChanged)
    Q_PROPERTY(QString output READ output NOTIFY outputChanged)
    Q_PROPERTY(QString projectRoot READ projectRoot NOTIFY projectRootChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(int currentDocumentId READ currentDocumentId NOTIFY currentDocumentChanged)
    Q_PROPERTY(QString currentDocumentTitle READ currentDocumentTitle NOTIFY currentDocumentChanged)
    Q_PROPERTY(QVariantList documents READ documents NOTIFY documentsChanged)
    Q_PROPERTY(int cursorPosition READ cursorPosition NOTIFY cursorStateChanged)
    Q_PROPERTY(int selectionStart READ selectionStart NOTIFY cursorStateChanged)
    Q_PROPERTY(int selectionEnd READ selectionEnd NOTIFY cursorStateChanged)
    Q_PROPERTY(qreal scrollX READ scrollX NOTIFY cursorStateChanged)
    Q_PROPERTY(qreal scrollY READ scrollY NOTIFY cursorStateChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)

public:
    explicit Backend(QObject *parent = nullptr);

    QString currentFile() const;
    QString editorText() const;
    QStringList projectFiles() const { return m_projectFiles; }
    QStringList openFiles() const;
    QString output() const { return m_output; }
    QString projectRoot() const { return m_projectRoot; }
    bool dirty() const;
    int currentDocumentId() const;
    QString currentDocumentTitle() const;
    QVariantList documents() const;
    int cursorPosition() const;
    int selectionStart() const;
    int selectionEnd() const;
    qreal scrollX() const;
    qreal scrollY() const;
    bool canUndo() const;
    bool canRedo() const;

    Q_INVOKABLE void openFile(const QString &path);
    Q_INVOKABLE void setEditorText(const QString &text);
    Q_INVOKABLE void saveFile();
    Q_INVOKABLE bool saveFileAs(const QString &path);
    Q_INVOKABLE void newFile();
    Q_INVOKABLE void refreshProject();
    Q_INVOKABLE void runNoxium(const QString &action);
    Q_INVOKABLE void command(const QString &name);
    Q_INVOKABLE void closeFile(const QString &path);
    Q_INVOKABLE void closeDocument(int id);
    Q_INVOKABLE void activateDocument(int id);
    Q_INVOKABLE void setCursorState(int cursorPosition, int selectionStart, int selectionEnd);
    Q_INVOKABLE void setScrollState(qreal x, qreal y);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void attachSyntaxHighlighter(QObject *document);

signals:
    void currentFileChanged();
    void editorTextChanged();
    void projectFilesChanged();
    void openFilesChanged();
    void outputChanged();
    void projectRootChanged();
    void dirtyChanged();
    void currentDocumentChanged();
    void documentsChanged();
    void cursorStateChanged();
    void historyChanged();

private:
    struct ViewState {
        int id = -1;
        QString file;
        QString title;
        QString text;
        bool dirty = false;
        int cursorPosition = 0;
        int selectionStart = 0;
        int selectionEnd = 0;
        qreal scrollX = 0;
        qreal scrollY = 0;
        bool canUndo = false;
        bool canRedo = false;
    };

    Document *currentDocument();
    const Document *currentDocument() const;
    int indexOfDocument(int id) const;
    int indexOfPath(const QString &absolutePath) const;
    void activateIndex(int index);
    ViewState viewState() const;
    void emitViewChanges(const ViewState &before);
    bool writeDocument(const Document &document, const QString &path);
    bool saveDocument(Document &document);

    void setOutput(const QString &text);
    void updateProjectRoot(const QString &path);
    void finishProcess(int exitCode, QProcess::ExitStatus status);

    QVector<Document> m_documents;
    int m_currentIndex = -1;
    int m_nextDocumentId = 1;
    int m_nextUntitledNumber = 1;
    QStringList m_projectFiles;
    QString m_output;
    QString m_projectRoot;
    QProcess *m_process = nullptr;
    QPointer<QSyntaxHighlighter> m_highlighter;
};
