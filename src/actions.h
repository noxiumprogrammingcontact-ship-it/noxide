#pragma once

#include <QObject>
#include <QString>
#include <QList>

struct ActionInfo {
    QString key;
    QString label;
    QString category;
    QString shortcut;
};

// Central registry of editor actions. Actions are registered with a
// default shortcut; the shortcut can be changed with setKeybinding.
class ActionRegistry : public QObject
{
    Q_OBJECT

public:
    explicit ActionRegistry(QObject *parent = nullptr);

    void registerAction(const QString &id, const QString &label, const QString &category, const QString &shortcut);
    void setKeybinding(const QString &id, const QString &sequence);
    QString keybindingFor(const QString &id) const;
    QString shortcutFor(const QString &id) const;
    QList<ActionInfo> actions() const;
    bool handleKey(const QString &sequence) const;

signals:
    void actionsChanged();
    void keybindingChanged(const QString &id);

private:
    QList<ActionInfo> m_actions;
};
