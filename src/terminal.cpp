#include "terminal.h"

#include <QDir>
#include <QSocketNotifier>

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <pty.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>

TerminalSession::TerminalSession(QObject *parent) : QObject(parent) {}

TerminalSession::~TerminalSession() { stop(); }

void TerminalSession::start(const QString &program, const QStringList &args, const QString &workingDirectory) {
    stop();
    m_output.clear();
    emit outputChanged();

    const QString prog = program.isEmpty() ? qEnvironmentVariable("SHELL", "/bin/bash") : program;
    QByteArray progBytes = prog.toLocal8Bit();
    QVector<QByteArray> argBytes;
    argBytes << progBytes;
    for (const QString &a : args) argBytes << a.toLocal8Bit();
    QVector<char *> argv;
    for (auto &b : argBytes) argv << b.data();
    argv << nullptr;

    winsize ws{};
    ws.ws_col = 120;
    ws.ws_row = 30;
    pid_t pid = forkpty(&m_masterFd, nullptr, nullptr, &ws);
    if (pid == 0) {
        if (!workingDirectory.isEmpty())
            ::chdir(workingDirectory.toLocal8Bit().constData());
        setenv("TERM", "xterm-256color", 1);
        execvp(progBytes.constData(), argv.data());
        _exit(127);
    }
    if (pid < 0) {
        m_output += QStringLiteral("Failed to start terminal\n");
        emit outputChanged();
        return;
    }
    m_pid = pid;
    int flags = fcntl(m_masterFd, F_GETFL, 0);
    fcntl(m_masterFd, F_SETFL, flags | O_NONBLOCK);
    m_notifier = new QSocketNotifier(m_masterFd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &TerminalSession::readOutput);
    m_running = true;
    emit runningChanged();
}

void TerminalSession::readOutput() {
    if (m_masterFd < 0) return;
    char buf[4096];
    for (;;) {
        ssize_t n = ::read(m_masterFd, buf, sizeof(buf));
        if (n > 0) {
            m_output += QString::fromLocal8Bit(buf, int(n));
            // keep terminal buffer bounded
            if (m_output.size() > 200000)
                m_output = m_output.right(150000);
            emit outputChanged();
        } else {
            break;
        }
    }
    int status = 0;
    if (m_pid > 0 && waitpid(m_pid, &status, WNOHANG) > 0) {
        m_running = false;
        emit runningChanged();
        if (m_notifier) { m_notifier->setEnabled(false); m_notifier->deleteLater(); m_notifier = nullptr; }
        if (m_masterFd >= 0) { ::close(m_masterFd); m_masterFd = -1; }
        m_pid = -1;
    }
}

void TerminalSession::writeInput(const QString &text) {
    if (m_masterFd < 0) return;
    const QByteArray bytes = text.toLocal8Bit();
    ::write(m_masterFd, bytes.constData(), size_t(bytes.size()));
}

void TerminalSession::stop() {
    if (m_notifier) { m_notifier->setEnabled(false); m_notifier->deleteLater(); m_notifier = nullptr; }
    if (m_pid > 0) {
        ::kill(m_pid, SIGTERM);
        waitpid(m_pid, nullptr, WNOHANG);
        m_pid = -1;
    }
    if (m_masterFd >= 0) { ::close(m_masterFd); m_masterFd = -1; }
    if (m_running) { m_running = false; emit runningChanged(); }
}

void TerminalSession::clear() { m_output.clear(); emit outputChanged(); }
