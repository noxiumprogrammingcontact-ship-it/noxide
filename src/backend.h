#pragma once

#include "actions.h"
#include "document.h"
#include "lspclient.h"
#include "projectexplorer.h"
#include "terminal.h"
#include "pluginmanager.h"

#include <QHash>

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
    Q_PROPERTY(int splitDocumentId READ splitDocumentId NOTIFY splitChanged)
    Q_PROPERTY(bool splitEnabled READ splitEnabled NOTIFY splitChanged)
    Q_PROPERTY(QString splitOrientation READ splitOrientation NOTIFY splitChanged)
    Q_PROPERTY(QString splitText READ splitText NOTIFY splitStateChanged)
    Q_PROPERTY(QString splitTitle READ splitTitle NOTIFY splitStateChanged)
    Q_PROPERTY(QString splitFile READ splitFile NOTIFY splitStateChanged)
    Q_PROPERTY(bool splitDirty READ splitDirty NOTIFY splitStateChanged)
    Q_PROPERTY(int splitCursorPosition READ splitCursorPosition NOTIFY splitCursorStateChanged)
    Q_PROPERTY(int splitSelectionStart READ splitSelectionStart NOTIFY splitCursorStateChanged)
    Q_PROPERTY(int splitSelectionEnd READ splitSelectionEnd NOTIFY splitCursorStateChanged)
    Q_PROPERTY(qreal splitScrollX READ splitScrollX NOTIFY splitCursorStateChanged)
    Q_PROPERTY(qreal splitScrollY READ splitScrollY NOTIFY splitCursorStateChanged)
    Q_PROPERTY(bool splitCanUndo READ splitCanUndo NOTIFY splitStateChanged)
    Q_PROPERTY(bool splitCanRedo READ splitCanRedo NOTIFY splitStateChanged)
    Q_PROPERTY(QString sessionPath READ sessionPath NOTIFY stateDirectoryChanged)
    Q_PROPERTY(QVariantList problems READ problems NOTIFY problemsChanged)
    Q_PROPERTY(QVariantList lspCompletions READ lspCompletions NOTIFY lspCompletionsChanged)
    Q_PROPERTY(QString lspHoverText READ lspHoverText NOTIFY lspHoverChanged)
    Q_PROPERTY(QVariantList breakpoints READ breakpoints NOTIFY breakpointsChanged)
    Q_PROPERTY(bool wordWrap READ wordWrap WRITE setWordWrap NOTIFY wordWrapChanged)
    Q_PROPERTY(bool largeFileMode READ largeFileMode NOTIFY largeFileModeChanged)
    Q_PROPERTY(ProjectExplorer *explorer READ explorer CONSTANT)
    Q_PROPERTY(TerminalSession *terminal READ terminal CONSTANT)
    Q_PROPERTY(PluginManager *plugins READ plugins CONSTANT)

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
    int splitDocumentId() const { return m_splitDocumentId; }
    bool splitEnabled() const;
    QString splitOrientation() const { return m_splitOrientation; }
    QString splitText() const;
    QString splitTitle() const;
    QString splitFile() const;
    bool splitDirty() const;
    int splitCursorPosition() const;
    int splitSelectionStart() const;
    int splitSelectionEnd() const;
    qreal splitScrollX() const;
    qreal splitScrollY() const;
    bool splitCanUndo() const;
    bool splitCanRedo() const;
    QString sessionPath() const;
    QString stateDirectory() const { return m_stateDirectory; }
    bool wordWrap() const { return m_wordWrap; }
    bool largeFileMode() const { return m_largeFileMode; }
    Q_INVOKABLE void setWordWrap(bool enabled);
    Q_INVOKABLE void checkForUpdates();
    ProjectExplorer *explorer() { return m_explorer; }
    TerminalSession *terminal() const { return m_terminal; }
    PluginManager *plugins() const { return m_plugins; }

    Q_INVOKABLE void openFile(const QString &path);
    Q_INVOKABLE void setEditorText(const QString &text);
    Q_INVOKABLE void toggleLineComment();
    Q_INVOKABLE void saveFile();
    Q_INVOKABLE bool saveFileAs(const QString &path);
    Q_INVOKABLE void newFile();
    Q_INVOKABLE void refreshProject();
    Q_INVOKABLE void runNoxium(const QString &action);
    Q_INVOKABLE void command(const QString &name);
    Q_INVOKABLE QVariantList tasks() const;
    Q_INVOKABLE void runTask(const QString &name);
    Q_INVOKABLE void toggleBreakpoint(int line);
    Q_INVOKABLE QVariantList breakpoints() const;
    Q_INVOKABLE void clearBreakpoints();

    // Git
    Q_INVOKABLE QVariantList gitStatus() const;
    Q_INVOKABLE QString gitDiff(const QString &path = QString()) const;
    Q_INVOKABLE bool gitStage(const QString &path);
    Q_INVOKABLE bool gitUnstage(const QString &path);
    Q_INVOKABLE bool gitCommit(const QString &message);
    Q_INVOKABLE QStringList gitBranches() const;
    Q_INVOKABLE bool gitCheckout(const QString &name);
    Q_INVOKABLE bool gitStash(const QString &message = QString());
    Q_INVOKABLE QString gitLog(int limit = 20) const;
    Q_INVOKABLE QString gitCurrentBranch() const;

    // Project/test workflow
    Q_INVOKABLE QStringList testFiles() const;
    Q_INVOKABLE void runTestFile(const QString &path);
    Q_INVOKABLE QVariantList actionInfos() const;
    Q_INVOKABLE void setActionKeybinding(const QString &id, const QString &sequence);
    Q_INVOKABLE QString actionKeybinding(const QString &id) const;
    Q_INVOKABLE bool handleActionKey(const QString &sequence) const;
    Q_INVOKABLE void closeFile(const QString &path);
    Q_INVOKABLE void closeDocument(int id);
    Q_INVOKABLE void activateDocument(int id);
    Q_INVOKABLE void setCursorState(int cursorPosition, int selectionStart, int selectionEnd);
    Q_INVOKABLE void setScrollState(qreal x, qreal y);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void attachSyntaxHighlighter(QObject *document);

    // Tabs
    Q_INVOKABLE void moveDocument(int from, int to);
    Q_INVOKABLE void moveDocumentById(int id, int toIndex);
    Q_INVOKABLE void closeOtherDocuments(int id);
    Q_INVOKABLE void closeAllDocuments();

    // Split view
    Q_INVOKABLE void openSplit(int id = -1);
    Q_INVOKABLE void toggleSplit();
    Q_INVOKABLE void closeSplit();
    Q_INVOKABLE void setSplitOrientation(const QString &orientation);
    Q_INVOKABLE void swapSplit();
    Q_INVOKABLE void setSplitText(const QString &text);
    Q_INVOKABLE void setSplitCursorState(int cursorPosition, int selectionStart, int selectionEnd);
    Q_INVOKABLE void setSplitScrollState(qreal x, qreal y);
    Q_INVOKABLE void undoSplit();
    Q_INVOKABLE void redoSplit();

    // Navigation
    Q_INVOKABLE int fuzzyScore(const QString &query, const QString &text) const;
    Q_INVOKABLE QVariantList quickOpen(const QString &query, int limit = 50) const;
    Q_INVOKABLE QVariantList workspaceSymbols(const QString &query, int limit = 100) const;
    Q_INVOKABLE QVariantList documentSymbols() const;
    Q_INVOKABLE QVariantMap lineColumn() const;
    Q_INVOKABLE bool gotoLine(int line, int column = 1);
    Q_INVOKABLE bool gotoOffset(int offset, int selectionEnd = -1);
    Q_INVOKABLE bool gotoLocation(const QString &path, int line = 1, int column = 1);

    // Search and replace
    Q_INVOKABLE QVariantMap findInFile(const QString &query, bool regex, bool caseSensitive,
                                       bool wholeWord) const;
    Q_INVOKABLE QVariantMap replaceAllInFile(const QString &query, const QString &replacement,
                                             bool regex, bool caseSensitive, bool wholeWord);
    Q_INVOKABLE bool replaceRange(int start, int end, const QString &replacement);
    Q_INVOKABLE bool replaceMatch(int start, int end, const QString &query, const QString &replacement,
                                  bool regex, bool caseSensitive, bool wholeWord);
    Q_INVOKABLE QVariantMap searchInProject(const QString &query, const QString &glob, bool regex,
                                            bool caseSensitive, bool wholeWord, int maxResults = 1000) const;
    Q_INVOKABLE QVariantMap previewProjectReplace(const QString &query, const QString &replacement,
                                                  const QString &glob, bool regex, bool caseSensitive,
                                                  bool wholeWord) const;
    Q_INVOKABLE QVariantMap applyProjectReplace(const QString &query, const QString &replacement,
                                                const QString &glob, bool regex, bool caseSensitive,
                                                bool wholeWord);

    // Session
    Q_INVOKABLE bool saveSession();
    Q_INVOKABLE bool restoreSession();
    Q_INVOKABLE void clearSession();
    Q_INVOKABLE void autosaveRecovery();
    Q_INVOKABLE bool restoreRecovery();
    void setStateDirectory(const QString &directory);

    // LSP
    Q_INVOKABLE void startLsp();
    Q_INVOKABLE void stopLsp();
    Q_INVOKABLE QVariantMap lspDiagnostics() const;
    Q_INVOKABLE QVariantList problems() const;
    Q_INVOKABLE void requestLspCompletion();
    Q_INVOKABLE void requestLspDefinition();
    Q_INVOKABLE void requestLspHover();
    Q_INVOKABLE void formatDocument();
    Q_INVOKABLE void renameSymbol(const QString &newName);
    Q_INVOKABLE QVariantList lspCompletions() const { return m_lspCompletions; }
    Q_INVOKABLE QString lspHoverText() const { return m_lspHoverText; }

signals:
    void updateAvailable(const QString &latestVersion, const QString &downloadUrl);
    void updateCheckFinished(bool updateFound, const QString &message);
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
    void splitChanged();
    void splitStateChanged();
    void splitCursorStateChanged();
    void stateDirectoryChanged();
    void problemsChanged();
    void wordWrapChanged();
    void largeFileModeChanged();
    void lspCompletionsChanged();
    void lspHoverChanged();
    void definitionFound(const QString &file, int line, int column);
    void breakpointsChanged();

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
    Document *documentById(int id);
    const Document *documentById(int id) const;
    Document *splitDocument();
    const Document *splitDocument() const;
    int indexOfDocument(int id) const;
    int indexOfPath(const QString &absolutePath) const;
    void activateIndex(int index);
    ViewState viewState() const;
    void emitViewChanges(const ViewState &before);
    void ensureSplitDistinct();
    void emitSplitChanges();
    int appendUntitledDocument();
    bool writeDocument(const Document &document, const QString &path);
    bool saveDocument(Document &document);

    void setOutput(const QString &text);
    void handleLspDiagnostics(const QString &uri, const QVariantList &items);
    void syncLspDocument();
    void registerDefaultActions();
    void updateProjectRoot(const QString &path);
    void handleFileRenamed(const QString &oldPath, const QString &newPath);
    void finishProcess(int exitCode, QProcess::ExitStatus status);

    QVector<Document> m_documents;
    int m_currentIndex = -1;
    int m_splitDocumentId = -1;
    QString m_splitOrientation = QStringLiteral("horizontal");
    int m_nextDocumentId = 1;
    int m_nextUntitledNumber = 1;
    QStringList m_projectFiles;
    QString m_output;
    QString m_projectRoot;
    QString m_stateDirectory;
    ProjectExplorer *m_explorer = nullptr;
    ActionRegistry m_actions;
    NoxiumLspClient *m_lsp = nullptr;
    QHash<QString, QVariantList> m_lspDiagnostics;
    bool m_wordWrap = false;
    bool m_largeFileMode = false;
    QVariantList m_lspCompletions;
    QString m_lspHoverText;
    TerminalSession *m_terminal = nullptr;
    QHash<QString, QVariantList> m_breakpoints; // file -> list of line ints
    PluginManager *m_plugins = nullptr;
    QProcess *m_process = nullptr;
    QVector<QPointer<QSyntaxHighlighter>> m_highlighters;
};
