#include "lspclient.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

NoxiumLspClient::NoxiumLspClient(const QString &command, const QStringList &arguments, QObject *parent)
    : QObject(parent)
    , m_command(command)
    , m_arguments(arguments)
{
}

void NoxiumLspClient::start()
{
    if (m_process)
        return;
    m_process = new QProcess(this);
    m_process->setReadChannel(QProcess::StandardOutput);
    connect(m_process, &QProcess::readyRead, this, &NoxiumLspClient::handleProcessOutput);
    connect(m_process, &QProcess::finished, this, [this]() {
        m_process = nullptr;
    });
    connect(m_process, &QProcess::started, this, [this]() {
        while (!m_pending.isEmpty()) {
            const QByteArray line = m_pending.takeFirst();
            m_process->write(line);
        }
    });
    m_process->start(m_command, m_arguments);
}

void NoxiumLspClient::initialize(const QString &rootUri)
{
    QJsonObject params;
    params.insert(QStringLiteral("processId"), QCoreApplication::applicationPid());
    if (!rootUri.isEmpty())
        params.insert(QStringLiteral("rootUri"), rootUri);
    m_initializeId = sendRequest(QStringLiteral("initialize"), params);
}

void NoxiumLspClient::sendNotification(const QString &method, const QJsonObject &params)
{
    QJsonObject message;
    message.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
    message.insert(QStringLiteral("method"), method);
    message.insert(QStringLiteral("params"), params);
    writeLine(message);
}

void NoxiumLspClient::didOpen(const QString &uri, const QString &text)
{
    QJsonObject params;
    QJsonObject textDocument;
    textDocument.insert(QStringLiteral("uri"), uri);
    textDocument.insert(QStringLiteral("text"), text);
    params.insert(QStringLiteral("textDocument"), textDocument);
    sendNotification(QStringLiteral("textDocument/didOpen"), params);
}

void NoxiumLspClient::didChange(const QString &uri, const QString &text)
{
    QJsonObject params;
    QJsonObject textDocument;
    textDocument.insert(QStringLiteral("uri"), uri);
    textDocument.insert(QStringLiteral("text"), text);
    params.insert(QStringLiteral("textDocument"), textDocument);
    sendNotification(QStringLiteral("textDocument/didChange"), params);
}

void NoxiumLspClient::didClose(const QString &uri)
{
    QJsonObject params;
    QJsonObject textDocument;
    textDocument.insert(QStringLiteral("uri"), uri);
    params.insert(QStringLiteral("textDocument"), textDocument);
    sendNotification(QStringLiteral("textDocument/didClose"), params);
}

void NoxiumLspClient::shutdown()
{
    if (!m_process || m_process->state() == QProcess::NotRunning)
        return;
    sendNotification(QStringLiteral("exit"), QJsonObject());
}

bool NoxiumLspClient::isRunning() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

void NoxiumLspClient::setRootUri(const QString &rootUri)
{
    m_rootUri = rootUri;
}

int NoxiumLspClient::sendRequest(const QString &method, const QJsonObject &params)
{
    QJsonObject message;
    message.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
    message.insert(QStringLiteral("id"), m_nextId++);
    message.insert(QStringLiteral("method"), method);
    message.insert(QStringLiteral("params"), params);
    writeLine(message);
    return m_nextId - 1;
}

void NoxiumLspClient::writeLine(const QJsonObject &message)
{
    const QByteArray line = QJsonDocument(message).toJson(QJsonDocument::Compact) + "\n";
    if (!m_process || m_process->state() != QProcess::Running) {
        m_pending.append(line);
        return;
    }
    m_process->write(line);
}

void NoxiumLspClient::handleProcessOutput()
{
    const QByteArray data = m_process->readAll();
    if (data.isEmpty())
        return;
    m_buffer.append(data);
    int index;
    while ((index = m_buffer.indexOf('\n')) >= 0) {
        QByteArray line = m_buffer.left(index);
        m_buffer.remove(0, index + 1);
        if (!line.isEmpty()) {
            if (!line.isEmpty() && line.at(line.size() - 1) == '\r')
                line.remove(line.size() - 1, 1);
            QJsonDocument document = QJsonDocument::fromJson(line);
            if (document.isObject())
                handleMessage(document.object());
        }
    }
}

void NoxiumLspClient::requestCompletion(const QString &uri, int line, int character) {
    QJsonObject params; QJsonObject td; td.insert("uri", uri); params.insert("textDocument", td);
    QJsonObject pos; pos.insert("line", line); pos.insert("character", character); params.insert("position", pos);
    m_pendingRequests.insert(sendRequest("textDocument/completion", params), "completion");
}
void NoxiumLspClient::requestHover(const QString &uri, int line, int character) {
    QJsonObject params; QJsonObject td; td.insert("uri", uri); params.insert("textDocument", td);
    QJsonObject pos; pos.insert("line", line); pos.insert("character", character); params.insert("position", pos);
    m_pendingRequests.insert(sendRequest("textDocument/hover", params), "hover");
}
void NoxiumLspClient::requestDefinition(const QString &uri, int line, int character) {
    QJsonObject params; QJsonObject td; td.insert("uri", uri); params.insert("textDocument", td);
    QJsonObject pos; pos.insert("line", line); pos.insert("character", character); params.insert("position", pos);
    m_pendingRequests.insert(sendRequest("textDocument/definition", params), "definition");
}
void NoxiumLspClient::requestFormatting(const QString &uri) {
    QJsonObject params; QJsonObject td; td.insert("uri", uri); params.insert("textDocument", td);
    QJsonObject opts; opts.insert("tabSize", 4); opts.insert("insertSpaces", true); params.insert("options", opts);
    m_pendingRequests.insert(sendRequest("textDocument/formatting", params), "formatting");
}
void NoxiumLspClient::requestRename(const QString &uri, int line, int character, const QString &newName) {
    QJsonObject params; QJsonObject td; td.insert("uri", uri); params.insert("textDocument", td);
    QJsonObject pos; pos.insert("line", line); pos.insert("character", character); params.insert("position", pos);
    params.insert("newName", newName);
    m_pendingRequests.insert(sendRequest("textDocument/rename", params), "rename");
}
void NoxiumLspClient::requestDocumentSymbols(const QString &uri) {
    QJsonObject params; QJsonObject td; td.insert("uri", uri); params.insert("textDocument", td);
    m_pendingRequests.insert(sendRequest("textDocument/documentSymbol", params), "symbols");
}

void NoxiumLspClient::handleMessage(const QJsonObject &message)
{
    if (message.contains(QStringLiteral("method"))) {
        const QString method = message.value(QStringLiteral("method")).toString();
        if (method == QStringLiteral("textDocument/publishDiagnostics")) {
            const QJsonObject params = message.value(QStringLiteral("params")).toObject();
            const QString uri = params.value(QStringLiteral("uri")).toString();
            QVariantList items;
            const QJsonArray diagArray = params.value(QStringLiteral("diagnostics")).toArray();
            for (int i = 0; i < diagArray.size(); ++i) {
                const QJsonObject diagnostic = diagArray.at(i).toObject();
                LspDiagnostic entry;
                const QJsonObject range = diagnostic.value(QStringLiteral("range")).toObject();
                const QJsonObject start = range.value(QStringLiteral("start")).toObject();
                entry.line = start.value(QStringLiteral("line")).toInt();
                entry.column = start.value(QStringLiteral("character")).toInt();
                entry.severity = diagnostic.value(QStringLiteral("severity")).toInt();
                entry.code = diagnostic.value(QStringLiteral("code")).toString();
                entry.message = diagnostic.value(QStringLiteral("message")).toString();
                QVariantMap map;
                map.insert(QStringLiteral("line"), entry.line);
                map.insert(QStringLiteral("column"), entry.column);
                map.insert(QStringLiteral("severity"), entry.severity);
                map.insert(QStringLiteral("code"), entry.code);
                map.insert(QStringLiteral("message"), entry.message);
                items.append(map);
            }
            emit diagnostics(uri, items);
        }
        return;
    }
    // Response to an outgoing request.
    const int id = message.value(QStringLiteral("id")).toInt();
    if (id == m_initializeId) {
        m_initialized = true;
        sendNotification(QStringLiteral("initialized"), QJsonObject());
        return;
    }
    const QString kind = m_pendingRequests.take(id);
    const QJsonValue result = message.value(QStringLiteral("result"));
    if (kind == "completion") {
        QVariantList items;
        if (result.isArray()) {
            for (const QJsonValue &v : result.toArray()) items.append(v.toObject().toVariantMap());
        } else if (result.isObject()) {
            for (const QJsonValue &v : result.toObject().value("items").toArray()) items.append(v.toObject().toVariantMap());
        }
        emit completionReady(items);
    } else if (kind == "hover") {
        QString text;
        if (result.isObject()) {
            const QJsonValue contents = result.toObject().value("contents");
            if (contents.isObject()) text = contents.toObject().value("value").toString();
            else if (contents.isString()) text = contents.toString();
        }
        emit hoverReady(text);
    } else if (kind == "definition") {
        if (result.isObject()) {
            const QJsonObject obj = result.toObject();
            const QJsonObject range = obj.value("range").toObject();
            const QJsonObject start = range.value("start").toObject();
            emit definitionReady(obj.value("uri").toString(), start.value("line").toInt(), start.value("character").toInt());
        } else if (result.isArray() && !result.toArray().isEmpty()) {
            const QJsonObject obj = result.toArray().first().toObject();
            const QJsonObject range = obj.value("range").toObject();
            const QJsonObject start = range.value("start").toObject();
            emit definitionReady(obj.value("uri").toString(), start.value("line").toInt(), start.value("character").toInt());
        }
    } else if (kind == "formatting") {
        QVariantList edits;
        if (result.isArray()) for (const QJsonValue &v : result.toArray()) edits.append(v.toObject().toVariantMap());
        emit formattingReady(edits);
    } else if (kind == "rename") {
        if (result.isObject()) emit renameReady(result.toObject().toVariantMap());
    } else if (kind == "symbols") {
        QVariantList items;
        if (result.isArray()) for (const QJsonValue &v : result.toArray()) items.append(v.toObject().toVariantMap());
        emit documentSymbolsReady(items);
    }
}
