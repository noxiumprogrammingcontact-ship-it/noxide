#include "projectexplorer.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>

namespace {
bool globMatch(const QString &pattern, const QString &text) {
    QString regex;
    regex.reserve(pattern.size() * 2);
    for (int i = 0; i < pattern.size(); ++i) {
        const QChar c = pattern.at(i);
        if (c == '*') {
            if (i + 1 < pattern.size() && pattern.at(i + 1) == '*') {
                regex += QStringLiteral(".*");
                ++i;
            } else {
                regex += QStringLiteral("[^/]*");
            }
        } else if (c == '?') {
            regex += QStringLiteral("[^/]");
        } else {
            regex += QRegularExpression::escape(QString(c));
        }
    }
    return QRegularExpression(QStringLiteral("^") + regex + QStringLiteral("$")).match(text).hasMatch();
}

QString normalizedRelative(const QString &path) {
    QString relative = path;
    relative.replace('\\', '/');
    while (relative.startsWith("./"))
        relative.remove(0, 2);
    while (relative.startsWith('/'))
        relative.remove(0, 1);
    return relative;
}

bool hasWildcard(const QString &pattern) {
    return pattern.contains('*') || pattern.contains('?');
}
}

ProjectExplorer::ProjectExplorer(QObject *parent) : QObject(parent) {
    m_ignorePatterns = {".git", "build", "node_modules", "__pycache__"};
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(120);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_debounce, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_debounce, qOverload<>(&QTimer::start));
    connect(&m_debounce, &QTimer::timeout, this, &ProjectExplorer::refresh);
}

void ProjectExplorer::setFilter(const QString &filter) {
    if (m_filter == filter)
        return;
    m_filter = filter;
    emit filterChanged();
    rebuild();
}

void ProjectExplorer::setShowHidden(bool showHidden) {
    if (m_showHidden == showHidden)
        return;
    m_showHidden = showHidden;
    emit showHiddenChanged();
    rebuild();
}

void ProjectExplorer::setIgnorePatterns(const QStringList &patterns) {
    if (m_ignorePatterns == patterns)
        return;
    m_ignorePatterns = patterns;
    emit ignorePatternsChanged();
    reloadRules();
    rebuild();
}

void ProjectExplorer::setRoot(const QString &path) {
    const QString absolute = path.isEmpty() ? QString() : QDir(path).absolutePath();
    if (m_root == absolute)
        return;
    m_root = absolute;
    m_expanded.clear();
    emit rootChanged();
    reloadRules();
    updateWatcher();
    rebuild();
}

void ProjectExplorer::refresh() {
    reloadRules();
    updateWatcher();
    rebuild();
}

void ProjectExplorer::reloadRules() {
    QStringList rules = m_ignorePatterns;
    if (!m_root.isEmpty()) {
        for (const QString &name : {QStringLiteral(".gitignore"), QStringLiteral(".noxideignore")}) {
            QFile file(QDir(m_root).filePath(name));
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
                continue;
            while (!file.atEnd()) {
                const QString line = QString::fromUtf8(file.readLine()).trimmed();
                if (!line.isEmpty() && !line.startsWith('#'))
                    rules.append(line);
            }
        }
    }
    rules.removeDuplicates();
    if (m_rules != rules) {
        m_rules = rules;
        emit rulesChanged();
    }
}

bool ProjectExplorer::matchesIgnoreRule(const QString &rawRule, const QString &relativePath, bool) const {
    QString rule = rawRule.trimmed();
    if (rule.startsWith('!'))
        rule.remove(0, 1);
    bool directoryOnly = rule.endsWith('/');
    if (directoryOnly)
        rule.chop(1);
    if (rule.isEmpty())
        return false;
    const bool anchored = rule.startsWith('/') || rule.contains('/');
    if (rule.startsWith('/'))
        rule.remove(0, 1);
    const QString normalized = normalizedRelative(relativePath);
    const QStringList parts = normalized.split('/', Qt::SkipEmptyParts);
    if (anchored) {
        if (globMatch(rule, normalized))
            return true;
        // A directory rule also ignores everything inside that directory.
        return normalized.startsWith(rule + "/");
    }
    for (const QString &part : parts) {
        if (hasWildcard(rule) ? globMatch(rule, part) : part == rule)
            return true;
    }
    return false;
}

bool ProjectExplorer::isIgnored(const QString &path, bool isDirectory) const {
    if (m_root.isEmpty())
        return false;
    const QString absolute = QFileInfo(path).absoluteFilePath();
    if (!absolute.startsWith(m_root + "/") && absolute != m_root)
        return false;
    const QString relative = QDir(m_root).relativeFilePath(absolute);
    if (relative.isEmpty() || relative == ".")
        return false;
    const bool dir = isDirectory || QFileInfo(absolute).isDir();
    // Hidden files are filtered separately; the ignore rules still apply to
    // .git and friends when showing hidden files.
    bool ignored = false;
    for (const QString &raw : m_rules) {
        const QString rule = raw.trimmed();
        if (rule.isEmpty() || rule.startsWith('#'))
            continue;
        const bool negate = rule.startsWith('!');
        const bool result = matchesIgnoreRule(rule, relative, dir);
        if (negate) {
            if (result)
                ignored = false;
        } else if (result) {
            ignored = true;
        }
    }
    return ignored;
}

bool ProjectExplorer::collectChildren(const QString &directory, QVector<Node> &nodes) const {
    QDir dir(directory);
    const QFileInfoList infos = dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::NoSymLinks,
                                                  QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo &info : infos) {
        const QString name = info.fileName();
        if (!m_showHidden && name.startsWith('.'))
            continue;
        if (isIgnored(info.absoluteFilePath(), info.isDir()))
            continue;
        Node node;
        node.name = name;
        node.path = info.absoluteFilePath();
        node.relativePath = QDir(m_root).relativeFilePath(node.path);
        node.isDir = info.isDir();
        nodes.append(node);
    }
    return !nodes.isEmpty();
}

bool ProjectExplorer::matchesFilters(const Node &node) const {
    if (m_filter.trimmed().isEmpty())
        return true;
    return node.relativePath.contains(m_filter.trimmed(), Qt::CaseInsensitive)
        || node.name.contains(m_filter.trimmed(), Qt::CaseInsensitive);
}

void ProjectExplorer::appendChildren(const QString &directory, int depth, QVariantList &list, bool filtering) {
    QVector<Node> nodes;
    collectChildren(directory, nodes);
    for (const Node &node : nodes) {
        const bool expanded = m_expanded.contains(node.path);
        if (filtering) {
            // While filtering, include only branches that lead to a match.
            const bool selfMatch = matchesFilters(node);
            if (node.isDir) {
                const int before = list.size();
                QVariantMap entry;
                entry.insert("name", node.name);
                entry.insert("path", node.path);
                entry.insert("relativePath", node.relativePath);
                entry.insert("isDir", true);
                entry.insert("depth", depth);
                entry.insert("expanded", true);
                list.append(entry);
                appendChildren(node.path, depth + 1, list, true);
                if (list.size() == before + 1 && !selfMatch)
                    list.removeLast();
            } else if (selfMatch) {
                if (!node.name.endsWith(".nox", Qt::CaseInsensitive))
                    continue;
                QVariantMap entry;
                entry.insert("name", node.name);
                entry.insert("path", node.path);
                entry.insert("relativePath", node.relativePath);
                entry.insert("isDir", false);
                entry.insert("depth", depth);
                entry.insert("expanded", false);
                list.append(entry);
            }
            continue;
        }
        if (!node.isDir && !node.name.endsWith(".nox", Qt::CaseInsensitive))
            continue;
        QVariantMap entry;
        entry.insert("name", node.name);
        entry.insert("path", node.path);
        entry.insert("relativePath", node.relativePath);
        entry.insert("isDir", node.isDir);
        entry.insert("depth", depth);
        entry.insert("expanded", expanded);
        list.append(entry);
        if (node.isDir && expanded)
            appendChildren(node.path, depth + 1, list, false);
    }
}

void ProjectExplorer::rebuild() {
    QVariantList fresh;
    if (!m_root.isEmpty() && QFileInfo::exists(m_root)) {
        const bool filtering = !m_filter.trimmed().isEmpty();
        appendChildren(m_root, 0, fresh, filtering);
    }
    if (fresh != m_entries) {
        m_entries = fresh;
        emit entriesChanged();
    }
}

void ProjectExplorer::updateWatcher() {
    if (m_watcher.directories().isEmpty() && m_watcher.files().isEmpty() && m_root.isEmpty())
        return;
    QStringList paths = m_watcher.directories() + m_watcher.files();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);
    if (m_root.isEmpty() || !QFileInfo(m_root).isDir())
        return;
    QStringList wanted;
    wanted.append(m_root);
    for (const QString &expanded : m_expanded) {
        if (QFileInfo(expanded).isDir())
            wanted.append(expanded);
    }
    // Watch expanded directories' parents as well so newly created children
    // and replaced directories are noticed.
    wanted.removeDuplicates();
    for (const QString &path : wanted) {
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);
    }
}

void ProjectExplorer::toggleDirectory(const QString &path) {
    const QString absolute = QFileInfo(path).absoluteFilePath();
    if (!QFileInfo(absolute).isDir())
        return;
    if (m_expanded.contains(absolute))
        m_expanded.remove(absolute);
    else
        m_expanded.insert(absolute);
    updateWatcher();
    rebuild();
}

bool ProjectExplorer::isExpanded(const QString &path) const {
    return m_expanded.contains(QFileInfo(path).absoluteFilePath());
}

void ProjectExplorer::expandTo(const QString &path) {
    const QString absolute = QFileInfo(path).absoluteFilePath();
    if (m_root.isEmpty() || !absolute.startsWith(m_root + "/"))
        return;
    const QString relative = QDir(m_root).relativeFilePath(absolute);
    const QStringList parts = relative.split('/', Qt::SkipEmptyParts);
    QString current = m_root;
    bool changed = false;
    for (int i = 0; i < parts.size() - 1; ++i) {
        current = QDir(current).filePath(parts.at(i));
        if (!m_expanded.contains(current)) {
            m_expanded.insert(current);
            changed = true;
        }
    }
    if (changed)
        updateWatcher();
    rebuild();
}

QString ProjectExplorer::relativePath(const QString &path) const {
    if (m_root.isEmpty())
        return path;
    return QDir(m_root).relativeFilePath(QFileInfo(path).absoluteFilePath());
}

QStringList ProjectExplorer::allFiles() const {
    QStringList files;
    if (m_root.isEmpty() || !QFileInfo(m_root).isDir())
        return files;
    QStringList pending{m_root};
    while (!pending.isEmpty()) {
        const QString directory = pending.takeLast();
        QDir dir(directory);
        const QFileInfoList infos = dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::NoSymLinks,
                                                      QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
        for (const QFileInfo &info : infos) {
            const QString name = info.fileName();
            if (!m_showHidden && name.startsWith('.'))
                continue;
            if (isIgnored(info.absoluteFilePath(), info.isDir()))
                continue;
            if (info.isDir())
                pending.append(info.absoluteFilePath());
            else if (name.endsWith(".nox", Qt::CaseInsensitive))
                files.append(info.absoluteFilePath());
        }
    }
    std::sort(files.begin(), files.end(), [this](const QString &left, const QString &right) {
        return QString::localeAwareCompare(relativePath(left), relativePath(right)) < 0;
    });
    return files;
}

bool ProjectExplorer::validName(const QString &name) const {
    return !name.isEmpty() && name != "." && name != ".." && !name.contains('/') && !name.contains('\\')
        && !name.contains(QChar(0));
}

QString ProjectExplorer::uniqueChildPath(const QString &directory, const QString &name) const {
    QDir dir(directory);
    if (!dir.exists(name))
        return dir.filePath(name);
    const QFileInfo info(name);
    const QString base = info.completeBaseName();
    const QString suffix = info.suffix().isEmpty() ? QString() : "." + info.suffix();
    for (int i = 2;; ++i) {
        const QString candidate = QStringLiteral("%1 %2%3").arg(base).arg(i).arg(suffix);
        if (!dir.exists(candidate))
            return dir.filePath(candidate);
    }
}

bool ProjectExplorer::createFile(const QString &relativePath, const QString &contents) {
    if (m_root.isEmpty())
        return false;
    const QString cleaned = normalizedRelative(relativePath);
    if (cleaned.isEmpty() || cleaned.startsWith("../") || cleaned.contains("/../"))
        return false;
    QDir rootDir(m_root);
    const QString absolute = QFileInfo(rootDir.filePath(cleaned)).absoluteFilePath();
    if (!absolute.startsWith(m_root + "/"))
        return false;
    if (QFileInfo::exists(absolute))
        return false;
    if (!QDir().mkpath(QFileInfo(absolute).absolutePath()))
        return false;
    QFile file(absolute);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    file.write(contents.toUtf8());
    file.close();
    const QString parent = QFileInfo(absolute).absolutePath();
    if (parent != m_root)
        expandTo(absolute);
    refresh();
    return true;
}

bool ProjectExplorer::createDirectory(const QString &relativePath) {
    if (m_root.isEmpty())
        return false;
    const QString cleaned = normalizedRelative(relativePath);
    if (cleaned.isEmpty() || cleaned.startsWith("../") || cleaned.contains("/../"))
        return false;
    const QString absolute = QFileInfo(QDir(m_root).filePath(cleaned)).absoluteFilePath();
    if (!absolute.startsWith(m_root + "/") || QFileInfo::exists(absolute))
        return false;
    if (!QDir().mkpath(absolute))
        return false;
    const QString parent = QFileInfo(absolute).absolutePath();
    if (parent != m_root) {
        m_expanded.insert(parent);
        expandTo(absolute);
    }
    m_expanded.insert(absolute);
    updateWatcher();
    refresh();
    return true;
}

bool ProjectExplorer::renameEntry(const QString &path, const QString &newNameOrRelativePath) {
    if (m_root.isEmpty())
        return false;
    const QString absolute = QFileInfo(path).absoluteFilePath();
    if (!absolute.startsWith(m_root + "/") || !QFileInfo::exists(absolute))
        return false;
    if (newNameOrRelativePath.trimmed().isEmpty())
        return false;
    QString target;
    if (newNameOrRelativePath.contains('/')) {
        const QString cleaned = normalizedRelative(newNameOrRelativePath);
        if (cleaned.isEmpty() || cleaned.startsWith("../") || cleaned.contains("/../"))
            return false;
        target = QFileInfo(QDir(m_root).filePath(cleaned)).absoluteFilePath();
        if (!target.startsWith(m_root + "/"))
            return false;
    } else {
        if (!validName(newNameOrRelativePath))
            return false;
        target = QDir(QFileInfo(absolute).absolutePath()).filePath(newNameOrRelativePath);
    }
    if (target == absolute)
        return true;
    if (QFileInfo::exists(target))
        return false;
    if (!QDir().mkpath(QFileInfo(target).absolutePath()))
        return false;
    if (!QFile::rename(absolute, target))
        return false;
    // Move expansion state with the renamed directory.
    QSet<QString> updated;
    for (const QString &expanded : m_expanded) {
        if (expanded == absolute)
            updated.insert(target);
        else if (expanded.startsWith(absolute + "/"))
            updated.insert(target + expanded.mid(absolute.size()));
        else
            updated.insert(expanded);
    }
    m_expanded = updated;
    refresh();
    emit fileRenamed(absolute, target);
    return true;
}

bool ProjectExplorer::deleteEntry(const QString &path) {
    if (m_root.isEmpty())
        return false;
    const QString absolute = QFileInfo(path).absoluteFilePath();
    if (!absolute.startsWith(m_root + "/") || !QFileInfo::exists(absolute))
        return false;
    bool removed = false;
    if (QFileInfo(absolute).isDir())
        removed = QDir(absolute).removeRecursively();
    else
        removed = QFile::remove(absolute);
    if (!removed)
        return false;
    m_expanded.remove(absolute);
    refresh();
    return true;
}
