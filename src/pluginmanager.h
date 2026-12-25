#pragma once
#include <QObject>
#include <QVariantList>
#include <QStringList>

class PluginManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList plugins READ plugins NOTIFY pluginsChanged)
public:
    explicit PluginManager(QObject *parent = nullptr);
    QVariantList plugins() const { return m_plugins; }
    Q_INVOKABLE void loadAll();
    Q_INVOKABLE bool installFromPath(const QString &path);
    Q_INVOKABLE QStringList pluginDirs() const;
signals:
    void pluginsChanged();
    void pluginCommand(const QString &command, const QVariantMap &context);
private:
    QVariantList m_plugins;
};
