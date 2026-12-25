#include "actions.h"

ActionRegistry::ActionRegistry(QObject *parent)
    : QObject(parent)
{
}

void ActionRegistry::registerAction(const QString &id, const QString &label, const QString &category, const QString &shortcut)
{
    for (ActionInfo &action : m_actions) {
        if (action.key == id) {
            action.label = label;
            action.category = category;
            action.shortcut = shortcut;
            emit actionsChanged();
            return;
        }
    }
    ActionInfo action;
    action.key = id;
    action.label = label;
    action.category = category;
    action.shortcut = shortcut;
    m_actions.append(action);
    emit actionsChanged();
}

void ActionRegistry::setKeybinding(const QString &id, const QString &sequence)
{
    for (ActionInfo &action : m_actions) {
        if (action.key == id) {
            action.shortcut = sequence;
            emit keybindingChanged(id);
            return;
        }
    }
}

QString ActionRegistry::keybindingFor(const QString &id) const
{
    for (const ActionInfo &action : m_actions) {
        if (action.key == id)
            return action.shortcut;
    }
    return QString();
}

QString ActionRegistry::shortcutFor(const QString &id) const
{
    return keybindingFor(id);
}

QList<ActionInfo> ActionRegistry::actions() const
{
    return m_actions;
}

bool ActionRegistry::handleKey(const QString &sequence) const
{
    for (const ActionInfo &action : m_actions) {
        if (action.shortcut == sequence)
            return true;
    }
    return false;
}
