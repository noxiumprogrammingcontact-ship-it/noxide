#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QVariantList>

struct LspDiagnostic {
    int line = 0;
    int column = 0;
    int severity = 1;
    QString code;
    QString message;
};

// Minimal client for the Noxium language server (`noxium lsp`).
// The server speaks line-delimited JSON-RPC (one JSON object per line).
class NoxiumLspClient : public QObject
{
    Q_OBJECT

public:
    explicit NoxiumLspClient(const QString &command, const QStringList &arguments = {}, QObject *parent = nullptr);

    void start();
    void initialize(const QString &rootUri);
    void sendNotification(const QString &method, const QJsonObject &params);
    void didOpen(const QString &uri, const QString &text);
    void didChange(const QString &uri, const QString &text);
    void didClose(const QString &uri);
    void requestCompletion(const QString &uri, int line, int character);
    void requestHover(const QString &uri, int line, int character);
    void requestDefinition(const QString &uri, int line, int character);
    void requestFormatting(const QString &uri);
    void requestRename(const QString &uri, int line, int character, const QString &newName);
    void requestDocumentSymbols(const QString &uri);
    void shutdown();
    bool isRunning() const;
    void setRootUri(const QString &rootUri);

signals:
    void diagnostics(const QString &uri, const QVariantList &items);
    void completionReady(const QVariantList &items);
    void hoverReady(const QString &text);
    void definitionReady(const QString &uri, int line, int character);
    void formattingReady(const QVariantList &edits);
    void renameReady(const QVariantMap &edit);
    void documentSymbolsReady(const QVariantList &items);

private:
    void handleProcessOutput();
    void handleMessage(const QJsonObject &message);
    int sendRequest(const QString &method, const QJsonObject &params);
    void writeLine(const QJsonObject &message);

    QString m_command;
    QStringList m_arguments;
    QProcess *m_process = nullptr;
    QByteArray m_buffer;
    QList<QByteArray> m_pending;
    int m_nextId = 1;
    int m_initializeId = -1;
    bool m_initialized = false;
    bool m_stopped = false;
    QString m_rootUri;
    QHash<int, QString> m_pendingRequests;
};
