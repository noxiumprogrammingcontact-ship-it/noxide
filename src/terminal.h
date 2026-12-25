#pragma once

#include <QObject>
#include <QSocketNotifier>
#include <QString>

class TerminalSession : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString output READ output NOTIFY outputChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
public:
    explicit TerminalSession(QObject *parent = nullptr);
    ~TerminalSession() override;
    QString output() const { return m_output; }
    bool running() const { return m_running; }
    Q_INVOKABLE void start(const QString &program = QString(), const QStringList &args = {}, const QString &workingDirectory = QString());
    Q_INVOKABLE void writeInput(const QString &text);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void clear();
signals:
    void outputChanged();
    void runningChanged();
private:
    void readOutput();
    QString m_output;
    int m_masterFd = -1;
    int m_pid = -1;
    QSocketNotifier *m_notifier = nullptr;
    bool m_running = false;
};
