#include "backend.h"

#include <QDir>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDesktopServices>
#include <QUrl>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include "diff.h"
#include "language.h"
#include "navigation.h"
#include "search.h"

namespace {
struct SearchableFile {
    QString path;
    QString relativePath;
    QString text;
};

QVector<SearchableFile> collectSearchableFiles(const ProjectExplorer *explorer, const QString &glob) {
    QVector<SearchableFile> results;
    if (!explorer || explorer->root().isEmpty())
        return results;
    const QStringList files = explorer->allFiles();
    for (const QString &path : files) {
        const QString relative = explorer->relativePath(path);
        if (!matchesSearchGlob(glob, relative))
            continue;
        const QFileInfo info(path);
        if (!info.isFile() || info.size() > 5 * 1024 * 1024)
            continue;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QByteArray bytes = file.readAll();
        if (looksBinary(bytes))
            continue;
        results.append({QFileInfo(path).absoluteFilePath(), relative, QString::fromUtf8(bytes)});
    }
    return results;
}

}
#include <QTextStream>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QRegularExpression>
#include <QQuickTextDocument>

namespace {
class NoxiumHighlighter final : public QSyntaxHighlighter {
public:
    explicit NoxiumHighlighter(QTextDocument *document) : QSyntaxHighlighter(document) {}

protected:
    void highlightBlock(const QString &text) override {
        const QColor comment("#565f89");
        const QColor keyword("#bb9af7");
        const QColor string("#9ece6a");
        const QColor number("#ff9e64");
        const QColor function("#7dcfff");
        const QColor builtin("#73daca");
        const QColor type("#e0af68");
        auto paint = [this, &text](const QRegularExpression &expression, const QColor &color) {
            QTextCharFormat format;
            format.setForeground(color);
            auto match = expression.globalMatch(text);
            while (match.hasNext()) {
                const auto item = match.next();
                setFormat(item.capturedStart(), item.capturedLength(), format);
            }
        };
        paint(QRegularExpression(R"(\b(?:owner|import|use|bring|struct|function|f|fn|fnc|paras|params|takes|return|returns|gives|type|except|none|if|else|elif|otherwise|for|each|in|while|run|var|let|set|to|attempt|try|handle|catch|rescue|throw|fail|const|types|break|continue|and|or|not|is|yes|no|nothing|define|problem|means|fix|end)\b)"), keyword);
        paint(QRegularExpression(R"(\b(?:c|all|io|text|math|memory|time|characters|convert|data|noxmap|noxchart|chart|charts|datachart|webforge|web|wf|domain|map|fs|json|env|process|path|net|microservices|services|quantum|sentinel|forge|nexus|pulse|vault|cosmos|vision|neural|genesis|printf|print|println|show|say|ask|print|show_text|read_line|read_text_file|write_text_file|append_text_file|file_exists|format_text|length_of_text|join_text|split_text|trim_text|find_text|replace_text|make_uppercase|make_lowercase|text_contains|square_root_of|power_of|absolute_value|round_down|round_up|smallest_of|largest_of|to_whole_number|to_number|to_text|number_to_text|text_to_number|random_number|random_up_to|current_time_text|current_timestamp|sleep_for_milliseconds|is_letter|is_digit|is_space|length_of|append_to_list|remove_key|map_make|map_get|map_set|map_delete|map_has|map_keys|map_values|map_len|map_merge|keys_of|values_of|has_key|contains_item|range_from_to|make_json|read_json|text_to_json|microservice|service_route|service_start|service_info|service_health|quantum_workers|quantum_range|vault_set|vault_get|pulse_log|pulse_metric|http_server|http_start|http_stop|http_get|http_post|http_put|http_delete|http_json|http_status|safe_hash|constant_time_equal|safe_path|change_to|can_change_to|type_of|env_get|env_set|cwd|args_list|run_command|get_environment_value|assert|panic|len|typeof|str|int|float|starts_with|ends_with|contains|upper|lower|trim|split|join|replace|push|pop|keys|values|size|count|now|exists|exit|is_dir|mkdir|remove|delete|list_dir|read_dir|path_join|path_dir|path_base|path_ext|load_csv|save_csv|count_rows|keep_rows_where|sort_rows_by|first_rows|last_rows|pick_columns|column_values|sum_column|average_column|group_sum|make_bar_chart|make_line_chart|make_pie_chart|make_scatter_chart|json_text|json_read|json_body|json_reply|make_api|start_api|stop_api|api_get|api_post|api_put|api_delete|add_get_route|add_post_route|make_service|start_service|service_get|service_post|service_put|service_delete|make_web_app|web_page|web_api_get|web_api_post|web_api_put|web_api_delete|start_web_app|use_domain|web_link|domain_info|add_domain_host|make_public_domain_config)\b)"), builtin);
        paint(QRegularExpression(R"(\b(?:[0-9]+(?:\.[0-9]+)?)\b)"), number);
        paint(QRegularExpression(R"(\b(?:int|str|string|text|bool|boolean|float|number|list|array|map|object|dict|any|nil|none|true|false|yes|no|True|False|None)\b)"), type);
        paint(QRegularExpression(R"(\b[A-Z][A-Za-z0-9_]*\b)"), type);
        paint(QRegularExpression(R"(\b[A-Za-z_][A-Za-z0-9_]*(?=\s*\())"), function);
        paint(QRegularExpression(R"((//|#).*$)"), comment);
        // Strings are applied last so grammar words inside strings remain
        // string-colored instead of being mistaken for keywords or built-ins.
        paint(QRegularExpression(R"("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')"), string);
        // String interpolation: highlight {expr} inside string literals.
        // Noxium uses {{ / }} for literal braces and leaves {} / {0} as
        // printf-style placeholders.
        {
            auto interpStringRe = QRegularExpression(R"("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')");
            auto stringMatches = interpStringRe.globalMatch(text);
            while (stringMatches.hasNext()) {
                auto stringMatch = stringMatches.next();
                const int base = stringMatch.capturedStart();
                const QString str = stringMatch.capturedTexts().value(0);
                QRegularExpression groupRe(QStringLiteral("(?<!\\{)\\{([^{}]*)\\}(?!\\})"));
                auto groupMatches = groupRe.globalMatch(str);
                while (groupMatches.hasNext()) {
                    auto group = groupMatches.next();
                    const QString expr = group.captured(1).trimmed();
                    if (expr.isEmpty())
                        continue;
                    bool numeric = !expr.isEmpty();
                    for (const QChar &ch : expr) {
                        if (!ch.isDigit()) { numeric = false; break; }
                    }
                    if (numeric)
                        continue;
                    const int exprStart = base + group.capturedStart(1);
                    const int exprEnd = base + group.capturedEnd(1);
                    if (exprEnd <= exprStart)
                        continue;
                    QTextCharFormat varFormat;
                    varFormat.setForeground(type);
                    setFormat(exprStart, exprEnd - exprStart, varFormat);
                }
            }
        }
    }
};

bool isPristineBlank(const Document &document) {
    return document.isUntitled() && document.text().isEmpty() && document.savedText().isEmpty()
        && !document.canUndo() && !document.canRedo() && document.cursorPosition() == 0
        && document.selectionStart() == 0 && document.selectionEnd() == 0
        && document.scrollX() == 0 && document.scrollY() == 0;
}
}

Backend::Backend(QObject *parent) : QObject(parent) {
    m_stateDirectory = qEnvironmentVariable("NOXIDE_STATE_DIR");
    if (m_stateDirectory.isEmpty())
        m_stateDirectory = QDir::homePath() + "/.local/state/noxide";
    m_explorer = new ProjectExplorer(this);
    connect(m_explorer, &ProjectExplorer::entriesChanged, this, &Backend::refreshProject);
    connect(m_explorer, &ProjectExplorer::rootChanged, this, &Backend::refreshProject);
    connect(m_explorer, &ProjectExplorer::fileRenamed, this, &Backend::handleFileRenamed);
    m_terminal = new TerminalSession(this);
    m_plugins = new PluginManager(this);
    m_plugins->loadAll();
    registerDefaultActions();
    refreshProject();
    appendUntitledDocument();
    m_currentIndex = 0;
}

void Backend::registerDefaultActions() {
    m_actions.registerAction("new", tr("File: New File"), tr("File"), "Ctrl+N");
    m_actions.registerAction("save", tr("File: Save"), tr("File"), "Ctrl+S");
    m_actions.registerAction("toggleSidebar", tr("View: Toggle Sidebar"), tr("View"), "Ctrl+B");
    m_actions.registerAction("toggleSplit", tr("View: Toggle Split Editor"), tr("View"), "Ctrl+\\");
    m_actions.registerAction("swapSplit", tr("View: Swap Split Panes"), tr("View"), "Ctrl+Shift+\\");
    m_actions.registerAction("zoomIn", tr("View: Increase Font Size"), tr("View"), "Ctrl+=");
    m_actions.registerAction("zoomOut", tr("View: Decrease Font Size"), tr("View"), "Ctrl+-");
    m_actions.registerAction("zoomReset", tr("View: Reset Font Size"), tr("View"), "Ctrl+0");
    m_actions.registerAction("run", tr("Noxium: Run Current File"), tr("Noxium"), "Ctrl+R");
    m_actions.registerAction("check", tr("Noxium: Check Current File"), tr("Noxium"), "");
    m_actions.registerAction("test", tr("Noxium: Run Test Dashboard"), tr("Noxium"), "");
    m_actions.registerAction("build", tr("Noxium: Build Native Binary"), tr("Noxium"), "Ctrl+Shift+B");
    m_actions.registerAction("manifest", tr("Noxium: Validate Manifest"), tr("Noxium"), "");
    m_actions.registerAction("undo", tr("Edit: Undo"), tr("Edit"), "Ctrl+Z");
    m_actions.registerAction("redo", tr("Edit: Redo"), tr("Edit"), "Ctrl+Shift+Z");
    m_actions.registerAction("goToFile", tr("Go: Go to File..."), tr("Go"), "Ctrl+P");
    m_actions.registerAction("goToLine", tr("Go: Go to Line..."), tr("Go"), "Ctrl+G");
    m_actions.registerAction("goToSymbol", tr("Go: Go to Symbol in Editor..."), tr("Go"), "Ctrl+Shift+O");
    m_actions.registerAction("goToWorkspaceSymbol", tr("Go: Go to Symbol in Workspace..."), tr("Go"), "");
    m_actions.registerAction("edit.toggleComment", tr("Edit: Toggle Line Comment"), tr("Edit"), "Ctrl+/");
    m_actions.registerAction("toggleWordWrap", tr("View: Toggle Word Wrap"), tr("View"), "Alt+Z");
    m_actions.registerAction("formatDocument", tr("Edit: Format Document"), tr("Edit"), "Ctrl+Shift+I");
    m_actions.registerAction("lspDefinition", tr("Go: Go to Definition"), tr("Go"), "F12");
    m_actions.registerAction("lspHover", tr("Go: Hover Info"), tr("Go"), "Ctrl+K Ctrl+I");
    m_actions.registerAction("peekDefinition", tr("Go: Peek Definition"), tr("Go"), "Ctrl+Shift+F10");
    m_actions.registerAction("terminal.toggle", tr("Terminal: Toggle Terminal"), tr("Terminal"), "Ctrl+`");
    m_actions.registerAction("task.run", tr("Tasks: Run Task..."), tr("Tasks"), "Ctrl+Shift+T");
    m_actions.registerAction("debug.toggleBreakpoint", tr("Debug: Toggle Breakpoint"), tr("Debug"), "F9");
    m_actions.registerAction("debug.clearBreakpoints", tr("Debug: Clear Breakpoints"), tr("Debug"), "");
    m_actions.registerAction("git.status", tr("Git: Status"), tr("Git"), "");
    m_actions.registerAction("git.diff", tr("Git: Diff Current File"), tr("Git"), "");
    m_actions.registerAction("git.log", tr("Git: Log"), tr("Git"), "");
    m_actions.registerAction("settings.keybindings", tr("Settings: Show Keybindings"), tr("Settings"), "");
    m_actions.registerAction("help.about", tr("Help: About / Onboarding"), tr("Help"), "");
    m_actions.registerAction("perf.bench", tr("Perf: Run Quick Benchmark"), tr("Perf"), "");
}

int Backend::appendUntitledDocument() {
    m_documents.append(Document(m_nextDocumentId++, QString(),
                                tr("Untitled %1").arg(m_nextUntitledNumber++), QString()));
    return m_documents.size() - 1;
}

Document *Backend::documentById(int id) {
    const int index = indexOfDocument(id);
    return index >= 0 ? &m_documents[index] : nullptr;
}

const Document *Backend::documentById(int id) const {
    const int index = indexOfDocument(id);
    return index >= 0 ? &m_documents[index] : nullptr;
}

Document *Backend::splitDocument() {
    return m_splitDocumentId >= 0 ? documentById(m_splitDocumentId) : nullptr;
}

const Document *Backend::splitDocument() const {
    return m_splitDocumentId >= 0 ? documentById(m_splitDocumentId) : nullptr;
}

bool Backend::splitEnabled() const {
    return splitDocument() != nullptr;
}

QString Backend::splitText() const {
    const Document *document = splitDocument();
    return document ? document->text() : QString();
}

QString Backend::splitTitle() const {
    const Document *document = splitDocument();
    return document ? document->title() : QString();
}

QString Backend::splitFile() const {
    const Document *document = splitDocument();
    return document ? document->filePath() : QString();
}

bool Backend::splitDirty() const {
    const Document *document = splitDocument();
    return document && document->dirty();
}

int Backend::splitCursorPosition() const {
    const Document *document = splitDocument();
    return document ? document->cursorPosition() : 0;
}

int Backend::splitSelectionStart() const {
    const Document *document = splitDocument();
    return document ? document->selectionStart() : 0;
}

int Backend::splitSelectionEnd() const {
    const Document *document = splitDocument();
    return document ? document->selectionEnd() : 0;
}

qreal Backend::splitScrollX() const {
    const Document *document = splitDocument();
    return document ? document->scrollX() : 0;
}

qreal Backend::splitScrollY() const {
    const Document *document = splitDocument();
    return document ? document->scrollY() : 0;
}

bool Backend::splitCanUndo() const {
    const Document *document = splitDocument();
    return document && document->canUndo();
}

bool Backend::splitCanRedo() const {
    const Document *document = splitDocument();
    return document && document->canRedo();
}

QString Backend::sessionPath() const {
    return QDir(m_stateDirectory).filePath("session.json");
}

void Backend::setStateDirectory(const QString &directory) {
    if (m_stateDirectory == directory)
        return;
    m_stateDirectory = directory;
    emit stateDirectoryChanged();
}

Document *Backend::currentDocument() {
    if (m_currentIndex < 0 || m_currentIndex >= m_documents.size())
        return nullptr;
    return &m_documents[m_currentIndex];
}

const Document *Backend::currentDocument() const {
    if (m_currentIndex < 0 || m_currentIndex >= m_documents.size())
        return nullptr;
    return &m_documents[m_currentIndex];
}

QString Backend::currentFile() const {
    const Document *document = currentDocument();
    return document ? document->filePath() : QString();
}

QString Backend::editorText() const {
    const Document *document = currentDocument();
    return document ? document->text() : QString();
}

QStringList Backend::openFiles() const {
    QStringList paths;
    for (const Document &document : m_documents)
        if (!document.isUntitled())
            paths << document.filePath();
    return paths;
}

bool Backend::dirty() const {
    const Document *document = currentDocument();
    return document && document->dirty();
}

int Backend::currentDocumentId() const {
    const Document *document = currentDocument();
    return document ? document->id() : -1;
}

QString Backend::currentDocumentTitle() const {
    const Document *document = currentDocument();
    return document ? document->title() : QString();
}

QVariantList Backend::documents() const {
    QVariantList list;
    for (const Document &document : m_documents) {
        QVariantMap summary;
        summary.insert("id", document.id());
        summary.insert("path", document.filePath());
        summary.insert("title", document.title());
        summary.insert("dirty", document.dirty());
        list.append(summary);
    }
    return list;
}

int Backend::cursorPosition() const {
    const Document *document = currentDocument();
    return document ? document->cursorPosition() : 0;
}

int Backend::selectionStart() const {
    const Document *document = currentDocument();
    return document ? document->selectionStart() : 0;
}

int Backend::selectionEnd() const {
    const Document *document = currentDocument();
    return document ? document->selectionEnd() : 0;
}

qreal Backend::scrollX() const {
    const Document *document = currentDocument();
    return document ? document->scrollX() : 0;
}

qreal Backend::scrollY() const {
    const Document *document = currentDocument();
    return document ? document->scrollY() : 0;
}

bool Backend::canUndo() const {
    const Document *document = currentDocument();
    return document && document->canUndo();
}

bool Backend::canRedo() const {
    const Document *document = currentDocument();
    return document && document->canRedo();
}

Backend::ViewState Backend::viewState() const {
    ViewState state;
    const Document *document = currentDocument();
    if (!document)
        return state;
    state.id = document->id();
    state.file = document->filePath();
    state.title = document->title();
    state.text = document->text();
    state.dirty = document->dirty();
    state.cursorPosition = document->cursorPosition();
    state.selectionStart = document->selectionStart();
    state.selectionEnd = document->selectionEnd();
    state.scrollX = document->scrollX();
    state.scrollY = document->scrollY();
    state.canUndo = document->canUndo();
    state.canRedo = document->canRedo();
    return state;
}

void Backend::emitViewChanges(const ViewState &before) {
    const ViewState now = viewState();
    if (before.id != now.id || before.title != now.title)
        emit currentDocumentChanged();
    if (before.file != now.file)
        emit currentFileChanged();
    if (before.text != now.text)
        emit editorTextChanged();
    if (before.dirty != now.dirty) {
        emit dirtyChanged();
    }
    if (before.id != now.id || before.title != now.title || before.file != now.file
        || before.dirty != now.dirty)
        emit documentsChanged();
    if (before.id != now.id || before.cursorPosition != now.cursorPosition
        || before.selectionStart != now.selectionStart || before.selectionEnd != now.selectionEnd
        || before.scrollX != now.scrollX || before.scrollY != now.scrollY)
        emit cursorStateChanged();
    if (before.id != now.id || before.canUndo != now.canUndo || before.canRedo != now.canRedo)
        emit historyChanged();
}

int Backend::indexOfDocument(int id) const {
    for (int i = 0; i < m_documents.size(); ++i)
        if (m_documents[i].id() == id)
            return i;
    return -1;
}

int Backend::indexOfPath(const QString &absolutePath) const {
    for (int i = 0; i < m_documents.size(); ++i)
        if (!m_documents[i].isUntitled() && m_documents[i].filePath() == absolutePath)
            return i;
    return -1;
}

void Backend::activateIndex(int index) {
    if (index < 0 || index >= m_documents.size() || index == m_currentIndex)
        return;
    const ViewState before = viewState();
    m_currentIndex = index;
    emitViewChanges(before);
}

void Backend::setOutput(const QString &text) {
    if (m_output == text)
        return;
    m_output = text;
    emit outputChanged();
}

void Backend::updateProjectRoot(const QString &path) {
    QFileInfo info(path);
    QString root = info.isDir() ? info.absoluteFilePath() : info.absolutePath();
    QDir cursor(root);
    while (!cursor.isRoot() && !QFileInfo::exists(cursor.filePath("nox.toml")))
        cursor.cdUp();
    const QString next = QFileInfo::exists(cursor.filePath("nox.toml")) ? cursor.absolutePath() : root;
    if (m_projectRoot == next)
        return;
    m_projectRoot = next;
    emit projectRootChanged();
}

void Backend::refreshProject() {
    QDir root(m_projectRoot.isEmpty() ? QDir::currentPath() : m_projectRoot);
    if (QFileInfo::exists(root.filePath("nox.toml")) && m_projectRoot != root.absolutePath()) {
        m_projectRoot = root.absolutePath();
        emit projectRootChanged();
    }
    if (m_explorer && !root.absolutePath().isEmpty() && m_explorer->root() != root.absolutePath())
        m_explorer->setRoot(root.absolutePath());
    QStringList files;
    const QStringList found = root.entryList({"*.nox", "nox.toml"}, QDir::Files, QDir::Name);
    for (const QString &file : found)
        files << root.filePath(file);
    if (m_projectFiles != files) {
        m_projectFiles = files;
        emit projectFilesChanged();
    }
}

void Backend::handleFileRenamed(const QString &oldPath, const QString &newPath) {
    bool changed = false;
    bool splitChangedDocument = false;
    const ViewState before = viewState();
    const QStringList oldOpen = openFiles();
    for (Document &document : m_documents) {
        if (document.isUntitled() || document.filePath() != oldPath)
            continue;
        document.setFilePath(newPath);
        changed = true;
        if (document.id() == m_splitDocumentId)
            splitChangedDocument = true;
    }
    if (!changed)
        return;
    updateProjectRoot(newPath);
    refreshProject();
    emitViewChanges(before);
    if (oldOpen != openFiles())
        emit openFilesChanged();
    if (splitChangedDocument)
        emitSplitChanges();
}

void Backend::openFile(const QString &path) {
    const QString absolute = QFileInfo(path).absoluteFilePath();
    if (!absolute.endsWith(".nox", Qt::CaseInsensitive)) {
        setOutput(tr("Noxide only supports .nox files right now: %1").arg(absolute));
        return;
    }
    const int existing = indexOfPath(absolute);
    if (existing >= 0) {
        updateProjectRoot(absolute);
        refreshProject();
        activateIndex(existing);
        return;
    }
    QFile file(absolute);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setOutput(tr("Could not open %1").arg(absolute));
        return;
    }
    const QByteArray bytes = file.readAll();
    const bool large = bytes.size() > 2 * 1024 * 1024;
    if (large != m_largeFileMode) {
        m_largeFileMode = large;
        emit largeFileModeChanged();
    }
    const QString text = QString::fromUtf8(bytes);
    updateProjectRoot(absolute);

    const ViewState before = viewState();
    const QStringList oldOpen = openFiles();
    if (m_documents.size() == 1 && isPristineBlank(m_documents.first())) {
        // The untouched startup tab becomes the opened file instead of
        // leaving a stray empty tab beside it.
        m_documents[0] = Document(m_nextDocumentId++, absolute, QString(), text);
        m_currentIndex = 0;
    } else {
        m_documents.append(Document(m_nextDocumentId++, absolute, QString(), text));
        m_currentIndex = m_documents.size() - 1;
    }
    ensureSplitDistinct();
    emit documentsChanged();
    if (oldOpen != openFiles())
        emit openFilesChanged();
    emitViewChanges(before);
    refreshProject();
}

void Backend::newFile() {
    const int index = appendUntitledDocument();
    emit documentsChanged();
    activateIndex(index);
}

void Backend::activateDocument(int id) {
    int index = indexOfDocument(id);
    if (index < 0)
        return;
    // Clicking the tab that is currently in the secondary pane swaps the two
    // panes instead of showing the same document in both.
    if (index == indexOfDocument(m_splitDocumentId) && m_currentIndex >= 0 && index != m_currentIndex) {
        m_splitDocumentId = m_documents[m_currentIndex].id();
        emit splitChanged();
        emit splitStateChanged();
        emit splitCursorStateChanged();
    }
    const Document &document = m_documents[index];
    if (!document.isUntitled()) {
        updateProjectRoot(document.filePath());
        refreshProject();
    }
    activateIndex(index);
}

void Backend::setEditorText(const QString &text) {
    Document *document = currentDocument();
    if (!document) {
        newFile();
        document = currentDocument();
    }
    if (!document)
        return;
    const ViewState before = viewState();
    if (document->setText(text))
        emitViewChanges(before);
    syncLspDocument();
    autosaveRecovery();
}

void Backend::toggleLineComment() {
    Document *document = currentDocument();
    if (!document)
        return;
    int selStart = document->selectionStart();
    int selEnd = document->selectionEnd();
    if (selStart == selEnd) {
        const QString text = document->text();
        const int position = document->cursorPosition();
        int lineStart = position > 0 ? text.lastIndexOf('\n', position - 1) + 1 : 0;
        int lineEnd = text.indexOf('\n', position);
        if (lineEnd < 0)
            lineEnd = text.size();
        selStart = lineStart;
        selEnd = lineEnd;
    }
    bool commented = false;
    const QString updated = applyLineComment(document->text(), selStart, selEnd, &commented);
    if (updated == document->text())
        return;
    const ViewState before = viewState();
    if (document->setText(updated))
        emitViewChanges(before);
    syncLspDocument();
}

void Backend::setCursorState(int cursorPosition, int selectionStart, int selectionEnd) {
    if (Document *document = currentDocument())
        document->setCursor(cursorPosition, selectionStart, selectionEnd);
}

void Backend::setScrollState(qreal x, qreal y) {
    if (Document *document = currentDocument())
        document->setScroll(x, y);
}

void Backend::undo() {
    Document *document = currentDocument();
    if (!document)
        return;
    const ViewState before = viewState();
    if (document->undo())
        emitViewChanges(before);
}

void Backend::redo() {
    Document *document = currentDocument();
    if (!document)
        return;
    const ViewState before = viewState();
    if (document->redo())
        emitViewChanges(before);
}

bool Backend::writeDocument(const Document &document, const QString &path) {
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        setOutput(tr("Could not save %1").arg(path));
        return false;
    }
    const QByteArray bytes = document.text().toUtf8();
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        setOutput(tr("Save failed: %1").arg(path));
        return false;
    }
    if (!file.commit()) {
        setOutput(tr("Save failed: %1").arg(path));
        return false;
    }
    return true;
}

bool Backend::saveDocument(Document &document) {
    if (document.isUntitled()) {
        setOutput(tr("This file has no path yet."));
        return false;
    }
    const QString path = document.filePath();
    if (!writeDocument(document, path))
        return false;
    const ViewState before = viewState();
    document.markSaved();
    emitViewChanges(before);
    setOutput(tr("Saved %1").arg(path));
    return true;
}

void Backend::saveFile() {
    Document *document = currentDocument();
    if (!document)
        return;
    saveDocument(*document);
}

bool Backend::saveFileAs(const QString &path) {
    const QString absolute = QFileInfo(path).absoluteFilePath();
    Document *document = currentDocument();
    if (!document) {
        newFile();
        document = currentDocument();
    }
    if (!document)
        return false;
    for (const Document &other : m_documents) {
        if (&other != document && !other.isUntitled() && other.filePath() == absolute) {
            setOutput(tr("Another tab already has %1 open.").arg(absolute));
            return false;
        }
    }
    if (!writeDocument(*document, absolute))
        return false;
    const ViewState before = viewState();
    const QStringList oldOpen = openFiles();
    document->setFilePath(absolute);
    document->markSaved();
    updateProjectRoot(absolute);
    emitViewChanges(before);
    if (oldOpen != openFiles())
        emit openFilesChanged();
    refreshProject();
    setOutput(tr("Saved %1").arg(absolute));
    autosaveRecovery();
    return true;
}

void Backend::closeDocument(int id) {
    const int index = indexOfDocument(id);
    if (index < 0)
        return;
    const ViewState before = viewState();
    const QStringList oldOpen = openFiles();
    const bool wasCurrent = index == m_currentIndex;
    const bool closedSplit = id == m_splitDocumentId;
    m_documents.removeAt(index);
    if (m_documents.isEmpty()) {
        m_currentIndex = -1;
        m_splitDocumentId = -1;
    } else if (wasCurrent) {
        m_currentIndex = qMin(index, m_documents.size() - 1);
    } else if (index < m_currentIndex) {
        --m_currentIndex;
    }
    if (closedSplit)
        m_splitDocumentId = -1;
    ensureSplitDistinct();
    emit documentsChanged();
    if (oldOpen != openFiles())
        emit openFilesChanged();
    if (closedSplit) {
        emit splitChanged();
        emit splitStateChanged();
        emit splitCursorStateChanged();
    }
    emitViewChanges(before);
    autosaveRecovery();
}

void Backend::moveDocument(int from, int to) {
    if (from < 0 || from >= m_documents.size())
        return;
    moveDocumentById(m_documents[from].id(), to);
}

void Backend::moveDocumentById(int id, int toIndex) {
    const int from = indexOfDocument(id);
    if (from < 0)
        return;
    toIndex = qBound(0, toIndex, m_documents.size() - 1);
    if (from == toIndex)
        return;
    const QStringList oldOpen = openFiles();
    const int currentId = currentDocumentId();
    m_documents.move(from, toIndex);
    m_currentIndex = indexOfDocument(currentId);
    emit documentsChanged();
    if (oldOpen != openFiles())
        emit openFilesChanged();
}

void Backend::closeOtherDocuments(int id) {
    const int keepIndex = indexOfDocument(id);
    if (keepIndex < 0)
        return;
    if (m_documents.size() == 1) {
        activateIndex(keepIndex);
        return;
    }
    const ViewState before = viewState();
    const QStringList oldOpen = openFiles();
    Document kept = m_documents[keepIndex];
    m_documents.clear();
    m_documents.append(kept);
    m_currentIndex = 0;
    if (m_splitDocumentId != kept.id())
        m_splitDocumentId = -1;
    ensureSplitDistinct();
    emit documentsChanged();
    if (oldOpen != openFiles())
        emit openFilesChanged();
    emit splitChanged();
    emit splitStateChanged();
    emit splitCursorStateChanged();
    emitViewChanges(before);
}

void Backend::closeAllDocuments() {
    if (m_documents.isEmpty())
        return;
    const ViewState before = viewState();
    const QStringList oldOpen = openFiles();
    m_documents.clear();
    m_currentIndex = -1;
    m_splitDocumentId = -1;
    emit documentsChanged();
    if (oldOpen != openFiles())
        emit openFilesChanged();
    emit splitChanged();
    emit splitStateChanged();
    emit splitCursorStateChanged();
    emitViewChanges(before);
}

void Backend::ensureSplitDistinct() {
    if (m_splitDocumentId < 0)
        return;
    if (indexOfDocument(m_splitDocumentId) < 0 || m_splitDocumentId == currentDocumentId())
        m_splitDocumentId = -1;
}

void Backend::emitSplitChanges() {
    emit splitStateChanged();
    emit splitCursorStateChanged();
}

void Backend::openSplit(int id) {
    if (m_documents.isEmpty())
        return;
    int targetIndex = indexOfDocument(id);
    if (id < 0 || targetIndex < 0 || id == currentDocumentId()) {
        targetIndex = -1;
        for (int i = 0; i < m_documents.size(); ++i) {
            if (i != m_currentIndex) {
                targetIndex = i;
                break;
            }
        }
    }
    if (targetIndex < 0) {
        // Only one tab is open, so give the second pane a fresh untitled tab
        // without changing which document the primary pane edits.
        targetIndex = appendUntitledDocument();
        emit documentsChanged();
    }
    m_splitDocumentId = m_documents[targetIndex].id();
    emit splitChanged();
    emitSplitChanges();
}

void Backend::toggleSplit() {
    if (splitEnabled())
        closeSplit();
    else
        openSplit();
}

void Backend::closeSplit() {
    if (m_splitDocumentId < 0)
        return;
    m_splitDocumentId = -1;
    emit splitChanged();
    emitSplitChanges();
}

void Backend::setSplitOrientation(const QString &orientation) {
    const QString value = orientation == QLatin1String("vertical") ? QStringLiteral("vertical")
                                                                   : QStringLiteral("horizontal");
    if (m_splitOrientation == value)
        return;
    m_splitOrientation = value;
    emit splitChanged();
}

void Backend::swapSplit() {
    Document *split = splitDocument();
    if (!split || !currentDocument())
        return;
    const ViewState before = viewState();
    const int oldCurrentId = currentDocumentId();
    const int splitId = m_splitDocumentId;
    const int splitIndex = indexOfDocument(splitId);
    if (splitIndex < 0)
        return;
    if (!split->isUntitled()) {
        updateProjectRoot(split->filePath());
        refreshProject();
    }
    m_splitDocumentId = oldCurrentId;
    m_currentIndex = splitIndex;
    emit splitChanged();
    emitSplitChanges();
    emitViewChanges(before);
}

void Backend::setSplitText(const QString &text) {
    Document *document = splitDocument();
    if (!document)
        return;
    const bool oldDirty = document->dirty();
    if (document->setText(text)) {
        if (oldDirty != document->dirty())
            emit documentsChanged();
        emitSplitChanges();
    }
}

void Backend::setSplitCursorState(int cursorPosition, int selectionStart, int selectionEnd) {
    if (Document *document = splitDocument())
        document->setCursor(cursorPosition, selectionStart, selectionEnd);
}

void Backend::setSplitScrollState(qreal x, qreal y) {
    if (Document *document = splitDocument())
        document->setScroll(x, y);
}

void Backend::undoSplit() {
    Document *document = splitDocument();
    if (!document)
        return;
    const bool oldDirty = document->dirty();
    if (document->undo()) {
        if (oldDirty != document->dirty())
            emit documentsChanged();
        emitSplitChanges();
    }
}

void Backend::redoSplit() {
    Document *document = splitDocument();
    if (!document)
        return;
    const bool oldDirty = document->dirty();
    if (document->redo()) {
        if (oldDirty != document->dirty())
            emit documentsChanged();
        emitSplitChanges();
    }
}

void Backend::closeFile(const QString &path) {
    if (path.isEmpty()) {
        if (Document *document = currentDocument(); document && document->isUntitled())
            closeDocument(document->id());
        return;
    }
    const int index = indexOfPath(QFileInfo(path).absoluteFilePath());
    if (index >= 0)
        closeDocument(m_documents[index].id());
}

int Backend::fuzzyScore(const QString &query, const QString &text) const {
    return ::fuzzyScore(query, text);
}

QVariantList Backend::quickOpen(const QString &query, int limit) const {
    if (!m_explorer)
        return {};
    const QString root = m_explorer->root();
    if (root.isEmpty())
        return {};
    QStringList relativePaths;
    const QStringList files = m_explorer->allFiles();
    relativePaths.reserve(files.size());
    for (const QString &file : files) {
        const QString relative = QDir(root).relativeFilePath(file);
        if (!relative.isEmpty() && !relative.startsWith(".."))
            relativePaths.append(relative);
    }
    return rankQuickOpenFiles(root, relativePaths, query, limit);
}

QVariantList Backend::workspaceSymbols(const QString &query, int limit) const {
    if (!m_explorer)
        return {};
    const QString root = m_explorer->root();
    if (root.isEmpty())
        return {};
    QStringList noxFiles;
    const QStringList files = m_explorer->allFiles();
    for (const QString &file : files) {
        if (file.endsWith(".nox", Qt::CaseInsensitive))
            noxFiles.append(file);
    }
    QHash<QString, QString> openTexts;
    for (const Document &document : m_documents) {
        if (!document.isUntitled())
            openTexts.insert(document.filePath(), document.text());
    }
    return searchWorkspaceSymbols(root, noxFiles, query, limit, openTexts);
}

QVariantList Backend::documentSymbols() const {
    const Document *document = currentDocument();
    if (!document)
        return {};
    QVariantList results;
    for (const NoxiumSymbol &symbol : analyzeNoxium(document->text())) {
        QVariantMap map;
        map.insert("name", symbol.name);
        map.insert("kind", symbol.kind);
        map.insert("line", symbol.line);
        map.insert("column", symbol.column);
        map.insert("endColumn", symbol.endColumn);
        map.insert("detail", symbol.detail);
        map.insert("signature", symbol.signature);
        map.insert("parent", symbol.parent);
        results.append(map);
    }
    return results;
}

QVariantMap Backend::lineColumn() const {
    const Document *document = currentDocument();
    QVariantMap result;
    if (!document) {
        result.insert("line", 1);
        result.insert("column", 1);
        result.insert("lineCount", 1);
        return result;
    }
    int line = 1;
    int column = 1;
    lineColumnForOffset(document->text(), document->cursorPosition(), line, column);
    result.insert("line", line);
    result.insert("column", column);
    result.insert("lineCount", document->text().count('\n') + 1);
    return result;
}

bool Backend::gotoLine(int line, int column) {
    Document *document = currentDocument();
    if (!document)
        return false;
    const int offset = offsetForLineColumn(document->text(), qMax(1, line), qMax(1, column));
    return gotoOffset(offset);
}

bool Backend::gotoOffset(int offset, int selectionEnd) {
    Document *document = currentDocument();
    if (!document)
        return false;
    const int length = document->text().size();
    const int position = qBound(0, offset, length);
    int end = position;
    if (selectionEnd >= 0)
        end = qBound(0, selectionEnd, length);
    document->setCursor(position, qMin(position, end), qMax(position, end));
    // Always emit so views pick up programmatic navigation even when the
    // cursor was already at the destination.
    emit cursorStateChanged();
    return true;
}

bool Backend::gotoLocation(const QString &path, int line, int column) {
    if (!path.isEmpty()) {
        openFile(path);
        const Document *document = currentDocument();
        if (!document)
            return false;
        const QString absolute = QFileInfo(path).absoluteFilePath();
        if (!document->isUntitled() && document->filePath() != absolute)
            return false;
    }
    return gotoLine(line, column);
}

QVariantMap Backend::findInFile(const QString &query, bool regex, bool caseSensitive, bool wholeWord) const {
    QVariantMap result;
    const Document *document = currentDocument();
    if (!document) {
        result.insert("ok", false);
        result.insert("error", tr("No active document"));
        return result;
    }
    SearchOptions options;
    options.regex = regex;
    options.caseSensitive = caseSensitive;
    options.wholeWord = wholeWord;
    const TextSearchResult found = searchText(document->text(), query, options);
    QVariantList matches;
    for (const SearchMatch &match : found.matches) {
        QVariantMap entry;
        entry.insert("start", match.start);
        entry.insert("end", match.end);
        entry.insert("line", match.line);
        entry.insert("column", match.column);
        entry.insert("lineText", match.lineText);
        entry.insert("matchText", match.matchText);
        matches.append(entry);
    }
    result.insert("ok", found.isValid());
    result.insert("error", found.error);
    result.insert("count", matches.size());
    result.insert("matches", matches);
    return result;
}

QVariantMap Backend::replaceAllInFile(const QString &query, const QString &replacement, bool regex,
                                      bool caseSensitive, bool wholeWord) {
    QVariantMap result;
    Document *document = currentDocument();
    if (!document) {
        result.insert("ok", false);
        result.insert("error", tr("No active document"));
        return result;
    }
    SearchOptions options;
    options.regex = regex;
    options.caseSensitive = caseSensitive;
    options.wholeWord = wholeWord;
    int replacements = 0;
    QString error;
    const QString original = document->text();
    const QString updated = replaceAllInText(original, query, replacement, options, &replacements, &error);
    if (!error.isEmpty()) {
        result.insert("ok", false);
        result.insert("error", error);
        result.insert("replacements", 0);
        return result;
    }
    if (replacements > 0) {
        const int cursor = document->cursorPosition();
        const int selStart = document->selectionStart();
        const int selEnd = document->selectionEnd();
        const ViewState before = viewState();
        if (document->setText(updated)) {
            document->setCursor(qBound(0, cursor, updated.size()),
                                qBound(0, qMin(selStart, updated.size()), updated.size()),
                                qBound(0, qMin(selEnd, updated.size()), updated.size()));
            emitViewChanges(before);
        }
    }
    result.insert("ok", true);
    result.insert("error", QString());
    result.insert("replacements", replacements);
    return result;
}

bool Backend::replaceRange(int start, int end, const QString &replacement) {
    Document *document = currentDocument();
    if (!document)
        return false;
    const int length = document->text().size();
    start = qBound(0, start, length);
    end = qBound(0, end, length);
    if (start > end)
        std::swap(start, end);
    const QString updated = document->text().left(start) + replacement + document->text().mid(end);
    const ViewState before = viewState();
    if (!document->setText(updated))
        return true;
    const int cursor = qMin(updated.size(), start + replacement.size());
    document->setCursor(cursor, cursor, cursor);
    emitViewChanges(before);
    return true;
}

bool Backend::replaceMatch(int start, int end, const QString &query, const QString &replacement,
                           bool regex, bool caseSensitive, bool wholeWord) {
    const Document *document = currentDocument();
    if (!document)
        return false;
    if (start < 0 || end > document->text().size() || start > end)
        return false;
    SearchOptions options;
    options.regex = regex;
    options.caseSensitive = caseSensitive;
    options.wholeWord = wholeWord;
    QString expanded;
    QString error;
    if (query.isEmpty()) {
        expanded = replacement;
    } else if (!replacementAtMatch(document->text(), start, query, replacement, options, &expanded, &error)) {
        if (!error.isEmpty())
            return false;
        expanded = replacement;
    }
    return replaceRange(start, end, expanded);
}

QVariantMap Backend::searchInProject(const QString &query, const QString &glob, bool regex,
                                     bool caseSensitive, bool wholeWord, int maxResults) const {
    QVariantMap result;
    SearchOptions options;
    options.regex = regex;
    options.caseSensitive = caseSensitive;
    options.wholeWord = wholeWord;
    QString error;
    const QRegularExpression expression = compileSearchExpression(query, options, &error);
    if (!error.isEmpty() || !expression.isValid()) {
        result.insert("ok", false);
        result.insert("error", error.isEmpty() ? tr("Invalid search query") : error);
        result.insert("count", 0);
        result.insert("files", QVariantList());
        return result;
    }
    if (query.isEmpty()) {
        result.insert("ok", true);
        result.insert("error", QString());
        result.insert("count", 0);
        result.insert("fileCount", 0);
        result.insert("truncated", false);
        result.insert("matches", QVariantList());
        result.insert("files", QVariantList());
        return result;
    }
    QVariantList matches;
    QVariantList files;
    QHash<QString, int> fileIndex;
    bool truncated = false;
    const QVector<SearchableFile> searchable = collectSearchableFiles(m_explorer, glob);
    for (const SearchableFile &file : searchable) {
        const TextSearchResult found = searchText(file.text, query, options);
        if (found.matches.isEmpty())
            continue;
        int index = fileIndex.value(file.path, -1);
        if (index < 0) {
            QVariantMap fileMap;
            fileMap.insert("path", file.path);
            fileMap.insert("relativePath", file.relativePath);
            fileMap.insert("count", 0);
            fileMap.insert("matches", QVariantList());
            files.append(fileMap);
            index = files.size() - 1;
            fileIndex.insert(file.path, index);
        }
        QVariantMap fileMap = files.at(index).toMap();
        QVariantList fileMatches = fileMap.value("matches").toList();
        int fileCount = fileMap.value("count").toInt();
        for (const SearchMatch &match : found.matches) {
            if (maxResults > 0 && matches.size() >= maxResults) {
                truncated = true;
                break;
            }
            QVariantMap entry;
            entry.insert("path", file.path);
            entry.insert("relativePath", file.relativePath);
            entry.insert("line", match.line);
            entry.insert("column", match.column);
            entry.insert("start", match.start);
            entry.insert("end", match.end);
            entry.insert("lineText", match.lineText);
            entry.insert("matchText", match.matchText);
            fileMatches.append(entry);
            matches.append(entry);
            ++fileCount;
        }
        fileMap.insert("matches", fileMatches);
        fileMap.insert("count", fileCount);
        files[index] = fileMap;
        if (truncated)
            break;
    }
    result.insert("ok", true);
    result.insert("error", QString());
    result.insert("count", matches.size());
    result.insert("fileCount", files.size());
    result.insert("truncated", truncated);
    result.insert("matches", matches);
    result.insert("files", files);
    return result;
}

QVariantMap Backend::previewProjectReplace(const QString &query, const QString &replacement,
                                           const QString &glob, bool regex, bool caseSensitive,
                                           bool wholeWord) const {
    QVariantMap result;
    SearchOptions options;
    options.regex = regex;
    options.caseSensitive = caseSensitive;
    options.wholeWord = wholeWord;
    QString error;
    compileSearchExpression(query, options, &error);
    if (!error.isEmpty()) {
        result.insert("ok", false);
        result.insert("error", error);
        result.insert("totalReplacements", 0);
        result.insert("files", QVariantList());
        return result;
    }
    if (query.isEmpty()) {
        result.insert("ok", true);
        result.insert("error", QString());
        result.insert("totalReplacements", 0);
        result.insert("fileCount", 0);
        result.insert("files", QVariantList());
        return result;
    }
    QVariantList files;
    int total = 0;
    for (const SearchableFile &file : collectSearchableFiles(m_explorer, glob)) {
        int count = 0;
        const QString updated = replaceAllInText(file.text, query, replacement, options, &count, &error);
        if (!error.isEmpty()) {
            result.insert("ok", false);
            result.insert("error", error);
            result.insert("totalReplacements", 0);
            result.insert("files", QVariantList());
            return result;
        }
        if (count == 0)
            continue;
        total += count;
        QVariantList changes;
        for (const DiffLine &line : diffLines(file.text, updated, 1)) {
            QVariantMap change;
            change.insert("kind", line.kind == DiffLine::Added ? "add"
                               : line.kind == DiffLine::Removed ? "remove" : "context");
            change.insert("oldLine", line.oldLine);
            change.insert("newLine", line.newLine);
            change.insert("text", line.text);
            changes.append(change);
        }
        QVariantMap entry;
        entry.insert("path", file.path);
        entry.insert("relativePath", file.relativePath);
        entry.insert("count", count);
        entry.insert("changes", changes);
        files.append(entry);
    }
    result.insert("ok", true);
    result.insert("error", QString());
    result.insert("totalReplacements", total);
    result.insert("fileCount", files.size());
    result.insert("files", files);
    return result;
}

QVariantMap Backend::applyProjectReplace(const QString &query, const QString &replacement,
                                         const QString &glob, bool regex, bool caseSensitive,
                                         bool wholeWord) {
    QVariantMap result;
    SearchOptions options;
    options.regex = regex;
    options.caseSensitive = caseSensitive;
    options.wholeWord = wholeWord;
    QString error;
    compileSearchExpression(query, options, &error);
    if (!error.isEmpty()) {
        result.insert("ok", false);
        result.insert("error", error);
        result.insert("totalReplacements", 0);
        result.insert("changedFiles", 0);
        return result;
    }
    if (query.isEmpty()) {
        result.insert("ok", true);
        result.insert("error", QString());
        result.insert("totalReplacements", 0);
        result.insert("changedFiles", 0);
        return result;
    }
    int total = 0;
    int changedFiles = 0;
    QStringList skippedDirty;
    QVector<int> updatedDocumentIds;
    const ViewState before = viewState();
    for (const SearchableFile &file : collectSearchableFiles(m_explorer, glob)) {
        int count = 0;
        const QString updated = replaceAllInText(file.text, query, replacement, options, &count, &error);
        if (!error.isEmpty()) {
            result.insert("ok", false);
            result.insert("error", error);
            result.insert("totalReplacements", total);
            result.insert("changedFiles", changedFiles);
            return result;
        }
        if (count == 0)
            continue;

        // Check whether an open dirty buffer corresponds to this file before
        // touching the disk so unsaved edits are not silently clobbered.
        bool blockedByDirtyBuffer = false;
        for (const Document &document : m_documents) {
            if (!document.isUntitled() && document.filePath() == file.path && document.dirty()) {
                blockedByDirtyBuffer = true;
                break;
            }
        }
        if (blockedByDirtyBuffer) {
            skippedDirty.append(file.relativePath);
            continue;
        }

        QSaveFile out(file.path);
        if (!out.open(QIODevice::WriteOnly)) {
            result.insert("ok", false);
            result.insert("error", tr("Could not write %1").arg(file.path));
            result.insert("totalReplacements", total);
            result.insert("changedFiles", changedFiles);
            return result;
        }
        const QByteArray bytes = updated.toUtf8();
        if (out.write(bytes) != bytes.size() || !out.commit()) {
            out.cancelWriting();
            result.insert("ok", false);
            result.insert("error", tr("Could not write %1").arg(file.path));
            result.insert("totalReplacements", total);
            result.insert("changedFiles", changedFiles);
            return result;
        }
        total += count;
        ++changedFiles;

        for (Document &document : m_documents) {
            if (document.isUntitled() || document.filePath() != file.path)
                continue;
            const int oldCursor = document.cursorPosition();
            const int oldSelStart = document.selectionStart();
            const int oldSelEnd = document.selectionEnd();
            document.restoreState(updated, updated,
                                  qBound(0, oldCursor, updated.size()),
                                  qBound(0, oldSelStart, updated.size()),
                                  qBound(0, oldSelEnd, updated.size()),
                                  document.scrollX(), document.scrollY());
            updatedDocumentIds.append(document.id());
        }
    }
    if (!updatedDocumentIds.isEmpty()) {
        emit documentsChanged();
        if (updatedDocumentIds.contains(m_splitDocumentId)) {
            emit splitChanged();
            emitSplitChanges();
        }
        emitViewChanges(before);
    }
    if (m_explorer)
        m_explorer->refresh();
    result.insert("ok", true);
    result.insert("error", QString());
    result.insert("totalReplacements", total);
    result.insert("changedFiles", changedFiles);
    result.insert("skippedDirty", skippedDirty);
    return result;
}

bool Backend::saveSession() {
    QDir().mkpath(m_stateDirectory);
    QJsonArray documentsArray;
    for (const Document &document : m_documents) {
        QJsonObject entry;
        entry.insert("path", document.filePath());
        entry.insert("untitledName", document.untitledName());
        entry.insert("text", document.text());
        entry.insert("savedText", document.savedText());
        entry.insert("cursorPosition", document.cursorPosition());
        entry.insert("selectionStart", document.selectionStart());
        entry.insert("selectionEnd", document.selectionEnd());
        entry.insert("scrollX", document.scrollX());
        entry.insert("scrollY", document.scrollY());
        documentsArray.append(entry);
    }
    QJsonObject root;
    root.insert("version", 1);
    root.insert("documents", documentsArray);
    root.insert("currentIndex", m_currentIndex);
    root.insert("splitIndex", indexOfDocument(m_splitDocumentId));
    root.insert("splitOrientation", m_splitOrientation);

    QSaveFile file(sessionPath());
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

bool Backend::restoreSession() {
    QFile file(sessionPath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    QJsonParseError error{};
    const QJsonDocument parsed = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !parsed.isObject())
        return false;
    const QJsonObject root = parsed.object();
    const QJsonArray documentsArray = root.value("documents").toArray();
    if (documentsArray.isEmpty())
        return false;

    const ViewState before = viewState();
    const QStringList oldOpen = openFiles();
    QVector<Document> restored;
    int highestUntitled = 0;
    for (int i = 0; i < documentsArray.size(); ++i) {
        const QJsonObject entry = documentsArray.at(i).toObject();
        QString path = entry.value("path").toString();
        QString text = entry.value("text").toString();
        QString savedText = entry.value("savedText").toString();
        if (!path.isEmpty()) {
            const QString absolute = QFileInfo(path).absoluteFilePath();
            path = absolute;
            QFile onDisk(absolute);
            if (onDisk.open(QIODevice::ReadOnly | QIODevice::Text)) {
                // The saved baseline follows the file on disk so the tab is
                // only dirty when it really has unsaved edits.
                savedText = QString::fromUtf8(onDisk.readAll());
                if (!entry.contains("text"))
                    text = savedText;
            }
        } else if (!entry.contains("savedText")) {
            savedText = QString();
        }
        QString untitledName = entry.value("untitledName").toString();
        if (path.isEmpty()) {
            if (untitledName.isEmpty())
                untitledName = tr("Untitled %1").arg(++highestUntitled);
            static const QRegularExpression numberRe(R"((\d+)\s*$)");
            const auto match = numberRe.match(untitledName);
            if (match.hasMatch())
                highestUntitled = qMax(highestUntitled, match.captured(1).toInt());
        }
        Document document(m_nextDocumentId++, path, untitledName, text);
        document.restoreState(text, savedText,
                              entry.value("cursorPosition").toInt(),
                              entry.value("selectionStart").toInt(),
                              entry.value("selectionEnd").toInt(),
                              entry.value("scrollX").toDouble(),
                              entry.value("scrollY").toDouble());
        restored.append(document);
    }
    if (restored.isEmpty())
        return false;
    m_documents = restored;
    m_nextUntitledNumber = qMax(m_nextUntitledNumber, highestUntitled + 1);
    m_currentIndex = qBound(0, root.value("currentIndex").toInt(), m_documents.size() - 1);
    const int splitIndex = root.value("splitIndex").toInt(-1);
    m_splitDocumentId = splitIndex >= 0 && splitIndex < m_documents.size()
                            ? m_documents[splitIndex].id()
                            : -1;
    const QString orientation = root.value("splitOrientation").toString();
    m_splitOrientation = orientation == QLatin1String("vertical") ? QStringLiteral("vertical")
                                                                   : QStringLiteral("horizontal");
    ensureSplitDistinct();
    const Document *current = currentDocument();
    if (current && !current->isUntitled())
        updateProjectRoot(current->filePath());
    refreshProject();
    emit documentsChanged();
    if (oldOpen != openFiles())
        emit openFilesChanged();
    emit splitChanged();
    emit splitStateChanged();
    emit splitCursorStateChanged();
    emitViewChanges(before);
    return true;
}

void Backend::clearSession() {
    QFile::remove(sessionPath());
}

void Backend::autosaveRecovery() {
    QDir dir(m_stateDirectory + "/recovery");
    dir.mkpath(".");
    QSet<QString> keep;
    for (const Document &document : m_documents) {
        const QString name = QString::number(document.id()) + ".json";
        keep.insert(name);
        if (!document.dirty() && !document.isUntitled()) {
            QFile::remove(dir.filePath(name));
            continue;
        }
        QJsonObject entry;
        entry.insert("path", document.filePath());
        entry.insert("untitledName", document.untitledName());
        entry.insert("text", document.text());
        entry.insert("savedText", document.savedText());
        entry.insert("cursorPosition", document.cursorPosition());
        entry.insert("selectionStart", document.selectionStart());
        entry.insert("selectionEnd", document.selectionEnd());
        entry.insert("scrollX", document.scrollX());
        entry.insert("scrollY", document.scrollY());
        QSaveFile file(dir.filePath(name));
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            const QByteArray bytes = QJsonDocument(entry).toJson(QJsonDocument::Indented);
            file.write(bytes);
            file.commit();
        }
    }
    const QFileInfoList files = dir.entryInfoList(QStringList() << "*.json", QDir::Files);
    for (const QFileInfo &info : files) {
        if (!keep.contains(info.fileName()))
            QFile::remove(info.absoluteFilePath());
    }
}

bool Backend::restoreRecovery() {
    QDir dir(m_stateDirectory + "/recovery");
    if (!dir.exists())
        return false;
    const QFileInfoList files = dir.entryInfoList(QStringList() << "*.json", QDir::Files);
    bool restoredAny = false;
    for (const QFileInfo &info : files) {
        QFile file(info.absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        const QJsonDocument parsed = QJsonDocument::fromJson(file.readAll());
        if (!parsed.isObject())
            continue;
        const QJsonObject entry = parsed.object();
        const QString path = entry.value("path").toString();
        const QString text = entry.value("text").toString();
        const QString savedText = entry.value("savedText").toString();
        QString untitledName = entry.value("untitledName").toString();
        Document document(m_nextDocumentId++, path, untitledName, text);
        document.restoreState(text, savedText,
                              entry.value("cursorPosition").toInt(),
                              entry.value("selectionStart").toInt(),
                              entry.value("selectionEnd").toInt(),
                              entry.value("scrollX").toDouble(),
                              entry.value("scrollY").toDouble());
        m_documents.append(document);
        restoredAny = true;
        file.remove();
    }
    if (restoredAny) {
        if (m_documents.size() > 1 && m_documents.first().isUntitled() && isPristineBlank(m_documents.first())) {
            m_documents.removeFirst();
        }
        if (m_currentIndex < 0 || m_currentIndex >= m_documents.size())
            m_currentIndex = m_documents.size() - 1;
        emit documentsChanged();
        emit openFilesChanged();
        emitViewChanges(viewState());
    }
    return restoredAny;
}

void Backend::setWordWrap(bool enabled) {
    if (m_wordWrap == enabled)
        return;
    m_wordWrap = enabled;
    emit wordWrapChanged();
}

void Backend::finishProcess(int exitCode, QProcess::ExitStatus status) {
    if (!m_process)
        return;
    const QString text = QString::fromUtf8(m_process->readAllStandardOutput())
                       + QString::fromUtf8(m_process->readAllStandardError());
    setOutput(text + tr("\n\nProcess finished with exit code %1.").arg(exitCode));
    if (status == QProcess::CrashExit)
        setOutput(m_output + tr("\nProcess crashed."));
    m_process->deleteLater();
    m_process = nullptr;
}

void Backend::runNoxium(const QString &action) {
    Document *document = currentDocument();
    if (action != "manifest") {
        if (!document || document->isUntitled()) {
            setOutput(tr("Save the file before running Noxium."));
            return;
        }
        if (document->dirty())
            saveFile();
    }
    if (m_process) {
        setOutput(tr("A Noxium command is already running."));
        return;
    }
    const QString currentPath = document ? document->filePath() : QString();
    QStringList args;
    if (action == "build")
        args << "build" << currentPath << "-o" << QFileInfo(currentPath).path() + "/" + QFileInfo(currentPath).completeBaseName();
    else if (action == "manifest")
        args << "manifest";
    else
        args << action << currentPath;
    m_process = new QProcess(this);
    m_process->setWorkingDirectory(m_projectRoot.isEmpty() ? QDir::currentPath() : m_projectRoot);
    connect(m_process, &QProcess::finished, this, &Backend::finishProcess);
    setOutput(tr("Running: noxium %1").arg(args.join(' ')));
    m_process->start("noxium", args);
}

void Backend::command(const QString &name) {
    if (name == "save") saveFile();
    else if (name == "new") newFile();
    else if (name == "undo") undo();
    else if (name == "redo") redo();
    else if (name == "run" || name == "check" || name == "test" || name == "build" || name == "manifest")
        runNoxium(name);
    else if (name == "toggleSplit") toggleSplit();
    else if (name == "swapSplit") swapSplit();
    else if (name == "edit.toggleComment") toggleLineComment();
    else if (name == "toggleWordWrap") setWordWrap(!m_wordWrap);
    else if (name == "formatDocument") formatDocument();
    else if (name == "lspDefinition") requestLspDefinition();
    else if (name == "lspHover") requestLspHover();
    else if (name == "peekDefinition") { requestLspHover(); requestLspDefinition(); }
    else if (name == "debug.clearBreakpoints") clearBreakpoints();
    else if (name == "git.status") { QString out; const auto items = gitStatus(); for (const QVariant &v: items){ auto m=v.toMap(); out += m.value("status").toString()+" "+m.value("path").toString()+"\n"; } setOutput(out.isEmpty()?tr("No git changes"):out); }
    else if (name == "git.diff") { setOutput(gitDiff(currentFile())); }
    else if (name == "git.log") { setOutput(gitLog()); }
    else if (name == "settings.keybindings") {
        QString out;
        for (const QVariant &v : actionInfos()) { auto m=v.toMap(); out += m.value("key").toString() + " = " + m.value("shortcut").toString() + "  (" + m.value("label").toString() + ")\n"; }
        setOutput(out);
    }
    else if (name == "help.about") {
        setOutput(tr("Noxide 0.1.0 - the official Noxium-only IDE.\nOpen a .nox file, use Ctrl+P for files, Ctrl+Shift+P for commands, Ctrl+R to run, Ctrl+Shift+I to format, F12 for definition.\nOnly .nox files are supported."));
    }
    else if (name == "perf.bench") {
        QElapsedTimer t; t.start();
        const auto files = projectFiles();
        const qint64 ms = t.elapsed();
        setOutput(tr("Perf: %1 project files indexed in %2 ms. Documents: %3. Large file mode: %4").arg(files.size()).arg(ms).arg(m_documents.size()).arg(m_largeFileMode ? "on" : "off"));
    }
}

QVariantList Backend::actionInfos() const {
    QVariantList result;
    for (const ActionInfo &action : m_actions.actions()) {
        QVariantMap map;
        map.insert("key", action.key);
        map.insert("label", action.label);
        map.insert("category", action.category);
        map.insert("shortcut", action.shortcut);
        result.append(map);
    }
    return result;
}

void Backend::setActionKeybinding(const QString &id, const QString &sequence) {
    m_actions.setKeybinding(id, sequence);
}

QString Backend::actionKeybinding(const QString &id) const {
    return m_actions.keybindingFor(id);
}

bool Backend::handleActionKey(const QString &sequence) const {
    return m_actions.handleKey(sequence);
}

void Backend::startLsp() {
    if (m_lsp)
        return;
    const QString command = QStandardPaths::findExecutable("noxium");
    if (command.isEmpty()) {
        setOutput(tr("noxium executable not found"));
        return;
    }
    m_lsp = new NoxiumLspClient(command, QStringList() << QStringLiteral("lsp"), this);
    connect(m_lsp, &NoxiumLspClient::diagnostics, this, &Backend::handleLspDiagnostics);
    connect(m_lsp, &NoxiumLspClient::completionReady, this, [this](const QVariantList &items) {
        m_lspCompletions = items; emit lspCompletionsChanged();
    });
    connect(m_lsp, &NoxiumLspClient::hoverReady, this, [this](const QString &text) {
        m_lspHoverText = text; emit lspHoverChanged();
        if (!text.isEmpty()) setOutput(text);
    });
    connect(m_lsp, &NoxiumLspClient::definitionReady, this, [this](const QString &uri, int line, int character) {
        if (uri.isEmpty()) return;
        openFile(uri);
        gotoLine(line + 1, character + 1);
        emit definitionFound(uri, line + 1, character + 1);
    });
    connect(m_lsp, &NoxiumLspClient::formattingReady, this, [this](const QVariantList &edits) {
        if (edits.isEmpty()) return;
        const QVariantMap edit = edits.first().toMap();
        const QString newText = edit.value("newText").toString();
        if (!newText.isEmpty() && newText != editorText()) setEditorText(newText);
    });
    connect(m_lsp, &NoxiumLspClient::renameReady, this, [this](const QVariantMap &edit) {
        const QVariantMap changes = edit.value("changes").toMap();
        Document *doc = currentDocument();
        if (!doc) return;
        const QVariantList edits = changes.value(doc->filePath()).toList();
        if (edits.isEmpty()) return;
        QString text = doc->text();
        QList<QVariantMap> sorted;
        for (const QVariant &v : edits) sorted.append(v.toMap());
        std::sort(sorted.begin(), sorted.end(), [](const QVariantMap &a, const QVariantMap &b){
            const auto as = a.value("range").toMap().value("start").toMap();
            const auto bs = b.value("range").toMap().value("start").toMap();
            if (as.value("line").toInt() != bs.value("line").toInt()) return as.value("line").toInt() > bs.value("line").toInt();
            return as.value("character").toInt() > bs.value("character").toInt();
        });
        auto offsetFor = [&](int line, int col) -> int {
            int off = 0; int l = 0; int i = 0;
            while (i < text.size() && l < line) { if (text.at(i) == '\n') { l++; off = i+1; } i++; }
            return qMin(off + col, text.size());
        };
        for (const QVariantMap &e : sorted) {
            const QVariantMap range = e.value("range").toMap();
            const QVariantMap start = range.value("start").toMap();
            const QVariantMap end = range.value("end").toMap();
            const int sOff = offsetFor(start.value("line").toInt(), start.value("character").toInt());
            const int eOff = offsetFor(end.value("line").toInt(), end.value("character").toInt());
            if (sOff >= 0 && eOff >= sOff && eOff <= text.size()) text.replace(sOff, eOff - sOff, e.value("newText").toString());
        }
        setEditorText(text);
    });
    QString root = projectRoot();
    if (root.isEmpty()) {
        const Document *document = currentDocument();
        if (document && !document->isUntitled())
            root = QFileInfo(document->filePath()).absolutePath();
    }
    m_lsp->setRootUri(root);
    m_lsp->start();
    m_lsp->initialize(root);
    for (Document &document : m_documents) {
        if (!document.isUntitled())
            m_lsp->didOpen(document.filePath(), document.text());
    }
}

void Backend::stopLsp() {
    if (m_lsp) {
        m_lsp->shutdown();
        m_lsp->deleteLater();
        m_lsp = nullptr;
    }
}

QVariantMap Backend::lspDiagnostics() const {
    QVariantMap result;
    for (auto it = m_lspDiagnostics.constBegin(); it != m_lspDiagnostics.constEnd(); ++it)
        result.insert(it.key(), it.value());
    return result;
}

QVariantList Backend::problems() const {
    QVariantList result;
    for (auto it = m_lspDiagnostics.constBegin(); it != m_lspDiagnostics.constEnd(); ++it) {
        const QVariantList items = it.value().toList();
        for (const QVariant &item : items) {
            QVariantMap map = item.toMap();
            map.insert("file", it.key());
            result.append(map);
        }
    }
    return result;
}

void Backend::requestLspCompletion() {
    if (!m_lsp || !m_lsp->isRunning()) { startLsp(); }
    if (!m_lsp) return;
    Document *doc = currentDocument();
    if (!doc || doc->isUntitled()) return;
    const QString text = doc->text().left(doc->cursorPosition());
    const int line = text.count('\n');
    const int col = text.size() - text.lastIndexOf('\n') - 1;
    m_lsp->requestCompletion(doc->filePath(), line, col);
}

void Backend::requestLspDefinition() {
    if (!m_lsp || !m_lsp->isRunning()) startLsp();
    if (!m_lsp) return;
    Document *doc = currentDocument();
    if (!doc || doc->isUntitled()) return;
    const QString text = doc->text().left(doc->cursorPosition());
    const int line = text.count('\n');
    const int col = text.size() - text.lastIndexOf('\n') - 1;
    m_lsp->requestDefinition(doc->filePath(), line, col);
}

void Backend::requestLspHover() {
    if (!m_lsp || !m_lsp->isRunning()) startLsp();
    if (!m_lsp) return;
    Document *doc = currentDocument();
    if (!doc || doc->isUntitled()) return;
    const QString text = doc->text().left(doc->cursorPosition());
    const int line = text.count('\n');
    const int col = text.size() - text.lastIndexOf('\n') - 1;
    m_lsp->requestHover(doc->filePath(), line, col);
}

void Backend::formatDocument() {
    Document *doc = currentDocument();
    if (!doc) return;
    if (m_lsp && m_lsp->isRunning() && !doc->isUntitled()) {
        m_lsp->requestFormatting(doc->filePath());
        return;
    }
    // Fallback: run noxium fmt on saved file, then reload.
    if (!doc->isUntitled()) {
        saveFile();
        QProcess proc;
        proc.start("noxium", QStringList() << "fmt" << doc->filePath());
        proc.waitForFinished(5000);
        QFile f(doc->filePath());
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QString text = QString::fromUtf8(f.readAll());
            if (text != doc->text()) setEditorText(text);
        }
        setOutput(tr("Formatted %1").arg(doc->filePath()));
    }
}

void Backend::renameSymbol(const QString &newName) {
    if (!m_lsp || !m_lsp->isRunning()) startLsp();
    if (!m_lsp || newName.trimmed().isEmpty()) return;
    Document *doc = currentDocument();
    if (!doc || doc->isUntitled()) return;
    const QString text = doc->text().left(doc->cursorPosition());
    const int line = text.count('\n');
    const int col = text.size() - text.lastIndexOf('\n') - 1;
    m_lsp->requestRename(doc->filePath(), line, col, newName.trimmed());
}


QStringList Backend::testFiles() const {
    QStringList out;
    const QString root = projectRoot();
    if (root.isEmpty()) return out;
    QDir dir(root + "/tests");
    if (!dir.exists()) dir = QDir(root);
    const QFileInfoList files = dir.entryInfoList(QStringList() << "test_*.nox", QDir::Files);
    for (const QFileInfo &fi : files) out << fi.absoluteFilePath();
    out.sort();
    return out;
}

void Backend::runTestFile(const QString &path) {
    if (path.isEmpty()) return;
    if (m_terminal) m_terminal->start(QStringLiteral("noxium"), QStringList() << "run" << path, projectRoot());
    setOutput(tr("Running test: %1").arg(path));
}

QVariantList Backend::tasks() const {
    QVariantList items;
    auto add = [&](const QString &name, const QString &command, const QString &detail) {
        QVariantMap m; m.insert("name", name); m.insert("command", command); m.insert("detail", detail); items.append(m);
    };
    // Noxium-only tasks
    if (!currentFile().isEmpty() && currentFile().endsWith(".nox")) {
        add("Noxium: Run", "noxium run " + currentFile(), "Run current file");
        add("Noxium: Check", "noxium check " + currentFile(), "Check current file");
        add("Noxium: Build", "noxium build " + currentFile() + " -o " + QFileInfo(currentFile()).completeBaseName(), "Build native binary");
    }
    const QString root = projectRoot();
    if (!root.isEmpty()) {
        if (QFileInfo::exists(root + "/nox.toml")) {
            add("Noxium: Test", "noxium test " + root + "/tests", "Run project tests");
            add("Noxium: Manifest", "noxium manifest " + root + "/nox.toml", "Validate manifest");
        }
    }
    return items;
}


void Backend::toggleBreakpoint(int line) {
    Document *doc = currentDocument();
    if (!doc || doc->isUntitled()) return;
    QVariantList list = m_breakpoints.value(doc->filePath());
    QVariantList next;
    bool removed = false;
    for (const QVariant &v : list) { if (v.toInt() == line) { removed = true; continue; } next.append(v); }
    if (!removed) next.append(line);
    m_breakpoints.insert(doc->filePath(), next);
    emit breakpointsChanged();
}

QVariantList Backend::breakpoints() const {
    QVariantList out;
    const Document *doc = currentDocument();
    if (!doc) return out;
    return m_breakpoints.value(doc->filePath());
}

void Backend::clearBreakpoints() {
    Document *doc = currentDocument();
    if (!doc) return;
    m_breakpoints.remove(doc->filePath());
    emit breakpointsChanged();
}


static QString runGit(const QString &root, const QStringList &args) {
    QProcess proc;
    proc.setWorkingDirectory(root);
    proc.start("git", args);
    proc.waitForFinished(5000);
    return QString::fromUtf8(proc.readAllStandardOutput()) + QString::fromUtf8(proc.readAllStandardError());
}

QVariantList Backend::gitStatus() const {
    QVariantList items;
    const QString root = projectRoot();
    if (root.isEmpty()) return items;
    const QString out = runGit(root, {"status", "--porcelain"});
    const QStringList lines = out.split('\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        if (line.size() < 4) continue;
        QVariantMap m;
        m.insert("status", line.left(2).trimmed());
        m.insert("path", line.mid(3).trimmed());
        items.append(m);
    }
    return items;
}

QString Backend::gitDiff(const QString &path) const {
    const QString root = projectRoot();
    if (root.isEmpty()) return {};
    QStringList args = {"diff", "--"};
    if (!path.isEmpty()) args << path;
    QString out = runGit(root, args);
    if (out.trimmed().isEmpty()) {
        QStringList staged = {"diff", "--cached", "--"};
        if (!path.isEmpty()) staged << path;
        out = runGit(root, staged);
    }
    return out;
}

bool Backend::gitStage(const QString &path) {
    const QString root = projectRoot();
    if (root.isEmpty()) return false;
    runGit(root, {"add", "--", path});
    return true;
}

bool Backend::gitUnstage(const QString &path) {
    const QString root = projectRoot();
    if (root.isEmpty()) return false;
    runGit(root, {"reset", "HEAD", "--", path});
    return true;
}

bool Backend::gitCommit(const QString &message) {
    const QString root = projectRoot();
    if (root.isEmpty() || message.trimmed().isEmpty()) return false;
    const QString out = runGit(root, {"commit", "-m", message});
    setOutput(out);
    return !out.contains("nothing to commit");
}

QStringList Backend::gitBranches() const {
    const QString root = projectRoot();
    if (root.isEmpty()) return {};
    const QString out = runGit(root, {"branch", "--format=%(refname:short)"});
    return out.split('\n', Qt::SkipEmptyParts);
}

bool Backend::gitCheckout(const QString &name) {
    const QString root = projectRoot();
    if (root.isEmpty()) return false;
    const QString out = runGit(root, {"checkout", name});
    setOutput(out);
    refreshProject();
    return true;
}

bool Backend::gitStash(const QString &message) {
    const QString root = projectRoot();
    if (root.isEmpty()) return false;
    QStringList args = {"stash", "push"};
    if (!message.trimmed().isEmpty()) args << "-m" << message;
    setOutput(runGit(root, args));
    return true;
}

QString Backend::gitLog(int limit) const {
    const QString root = projectRoot();
    if (root.isEmpty()) return {};
    return runGit(root, {"log", "--oneline", "-n", QString::number(limit)});
}

QString Backend::gitCurrentBranch() const {
    const QString root = projectRoot();
    if (root.isEmpty()) return {};
    return runGit(root, {"branch", "--show-current"}).trimmed();
}

void Backend::runTask(const QString &name) {
    const QVariantList list = tasks();
    for (const QVariant &v : list) {
        const QVariantMap m = v.toMap();
        if (m.value("name").toString() == name) {
            const QString cmd = m.value("command").toString();
            if (m_terminal) {
                m_terminal->start(QStringLiteral("/bin/bash"), QStringList() << "-lc" << cmd, projectRoot());
            }
            setOutput(tr("Running task: %1\n%2").arg(name, cmd));
            return;
        }
    }
    setOutput(tr("Task not found: %1").arg(name));
}


void Backend::handleLspDiagnostics(const QString &uri, const QVariantList &items) {
    m_lspDiagnostics[uri] = items;
    emit problemsChanged();
}

void Backend::syncLspDocument() {
    if (!m_lsp || !m_lsp->isRunning())
        return;
    if (m_largeFileMode)
        return;
    Document *document = currentDocument();
    if (document && !document->isUntitled()) {
        m_lsp->didChange(document->filePath(), document->text());
    }
}

void Backend::attachSyntaxHighlighter(QObject *document) {
    auto *quickDocument = qobject_cast<QQuickTextDocument *>(document);
    if (!quickDocument || !quickDocument->textDocument())
        return;
    m_highlighters.removeIf([](const QPointer<QSyntaxHighlighter> &highlighter) { return highlighter.isNull(); });
    for (const auto &highlighter : m_highlighters)
        if (highlighter->document() == quickDocument->textDocument())
            return;
    if (m_largeFileMode)
        return;
    auto *highlighter = new NoxiumHighlighter(quickDocument->textDocument());
    highlighter->rehighlight();
    m_highlighters.append(highlighter);
}

void Backend::checkForUpdates() {
    auto *nam = new QNetworkAccessManager(this);
    QNetworkRequest req(QUrl(QStringLiteral("https://api.github.com/repos/noxiumprogrammingcontact-ship-it/noxide/releases/latest")));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Noxide/0.1.0"));
    req.setRawHeader("Accept", "application/vnd.github+json");
    QNetworkReply *reply = nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, nam, reply]() {
        reply->deleteLater();
        nam->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit updateCheckFinished(false, QStringLiteral("Could not check for updates: %1").arg(reply->errorString()));
            return;
        }
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        const auto obj = doc.object();
        const QString latest = obj.value(QStringLiteral("tag_name")).toString().trimmed();
        const QString url = obj.value(QStringLiteral("html_url")).toString().trimmed();
        const QString current = QStringLiteral("0.1.0");
        const auto norm = [](QString v) { v = v.trimmed(); if (v.startsWith('v') || v.startsWith('V')) v = v.mid(1); return v; };
        const QString latestN = norm(latest);
        const QString currentN = norm(current);
        if (latestN.isEmpty()) {
            emit updateCheckFinished(false, QStringLiteral("No release information found."));
            return;
        }
        if (latestN != currentN) {
            emit updateAvailable(latest.isEmpty() ? latestN : latest, url.isEmpty() ? QStringLiteral("https://github.com/noxiumprogrammingcontact-ship-it/noxide/releases/latest") : url);
        } else {
            emit updateCheckFinished(false, QStringLiteral("Noxide is up to date (%1).").arg(current));
        }
    });
}
