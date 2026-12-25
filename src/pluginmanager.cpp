#include "pluginmanager.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

PluginManager::PluginManager(QObject *parent) : QObject(parent) {}

QStringList PluginManager::pluginDirs() const {
    QStringList dirs;
    dirs << QDir::homePath() + "/.config/noxide/plugins";
    dirs << QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/noxide/plugins";
    return dirs;
}

void PluginManager::loadAll() {
    m_plugins.clear();
    for (const QString &dirPath : pluginDirs()) {
        QDir dir(dirPath);
        if (!dir.exists()) continue;
        const QFileInfoList entries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo &entry : entries) {
            QFile f(entry.absoluteFilePath() + "/plugin.json");
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
            if (!doc.isObject()) continue;
            QVariantMap m = doc.object().toVariantMap();
            m.insert("path", entry.absoluteFilePath());
            m.insert("id", m.value("id", entry.fileName()).toString());
            m.insert("name", m.value("name", entry.fileName()).toString());
            m_plugins.append(m);
        }
    }
    emit pluginsChanged();
}

bool PluginManager::installFromPath(const QString &path) {
    QFileInfo src(path);
    if (!src.exists() || !src.isDir()) return false;
    QDir destRoot(QDir::homePath() + "/.config/noxide/plugins");
    destRoot.mkpath(".");
    const QString dest = destRoot.filePath(src.fileName());
    QDir().mkpath(dest);
    // copy plugin.json and main.js/qml files (simple)
    const QFileInfoList files = QDir(src.absoluteFilePath()).entryInfoList(QDir::Files);
    for (const QFileInfo &fi : files) {
        QFile::remove(dest + "/" + fi.fileName());
        QFile::copy(fi.absoluteFilePath(), dest + "/" + fi.fileName());
    }
    loadAll();
    return true;
}
