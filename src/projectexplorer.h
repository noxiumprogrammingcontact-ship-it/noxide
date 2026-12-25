#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

// Recursive project tree for the explorer sidebar. It owns expansion state,
// filtering, ignore rules (.gitignore and .noxideignore), file operations, and
// a watcher that refreshes the tree when files change on disk.
class ProjectExplorer : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString root READ root NOTIFY rootChanged)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY showHiddenChanged)
    Q_PROPERTY(QStringList ignorePatterns READ ignorePatterns WRITE setIgnorePatterns NOTIFY ignorePatternsChanged)
    Q_PROPERTY(QStringList rules READ rules NOTIFY rulesChanged)

public:
    explicit ProjectExplorer(QObject *parent = nullptr);

    QString root() const { return m_root; }
    QVariantList entries() const { return m_entries; }
    QString filter() const { return m_filter; }
    bool showHidden() const { return m_showHidden; }
    QStringList ignorePatterns() const { return m_ignorePatterns; }
    QStringList rules() const { return m_rules; }

    void setFilter(const QString &filter);
    void setShowHidden(bool showHidden);
    void setIgnorePatterns(const QStringList &patterns);

    Q_INVOKABLE void setRoot(const QString &path);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void toggleDirectory(const QString &path);
    Q_INVOKABLE bool isExpanded(const QString &path) const;
    Q_INVOKABLE void expandTo(const QString &path);
    Q_INVOKABLE bool createFile(const QString &relativePath, const QString &contents = QString());
    Q_INVOKABLE bool createDirectory(const QString &relativePath);
    Q_INVOKABLE bool renameEntry(const QString &path, const QString &newNameOrRelativePath);
    Q_INVOKABLE bool deleteEntry(const QString &path);
    Q_INVOKABLE QStringList allFiles() const;
    Q_INVOKABLE QString relativePath(const QString &path) const;
    Q_INVOKABLE bool isIgnored(const QString &path, bool isDirectory = false) const;

signals:
    void rootChanged();
    void entriesChanged();
    void filterChanged();
    void showHiddenChanged();
    void ignorePatternsChanged();
    void rulesChanged();
    void fileRenamed(const QString &oldPath, const QString &newPath);

private:
    struct Node {
        QString name;
        QString path;
        QString relativePath;
        bool isDir = false;
    };

    void updateWatcher();
    void rebuild();
    void appendChildren(const QString &directory, int depth, QVariantList &list, bool filtering);
    bool collectChildren(const QString &directory, QVector<Node> &nodes) const;
    bool matchesFilters(const Node &node) const;
    void reloadRules();
    bool matchesIgnoreRule(const QString &pattern, const QString &relativePath, bool isDir) const;
    QString uniqueChildPath(const QString &directory, const QString &name) const;
    bool validName(const QString &name) const;

    QString m_root;
    QString m_filter;
    bool m_showHidden = false;
    QStringList m_ignorePatterns;
    QStringList m_rules;
    QSet<QString> m_expanded;
    QVariantList m_entries;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
};
