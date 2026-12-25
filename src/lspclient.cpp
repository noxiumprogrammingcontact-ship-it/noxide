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
    if (message.value(QStringLiteral("id")).toInt() == m_initializeId) {
        m_initialized = true;
        sendNotification(QStringLiteral("initialized"), QJsonObject());
    }
}
