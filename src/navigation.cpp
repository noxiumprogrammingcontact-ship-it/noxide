#include "navigation.h"

#include "language.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QUrl>
#include <algorithm>

namespace {
bool isSeparator(QChar c) {
    return c == '/' || c == '\\' || c == '_' || c == '-' || c == '.' || c == ' ' || c == ':';
}

bool isWordBoundary(const QString &text, int index) {
    if (index <= 0)
        return true;
    const QChar previous = text.at(index - 1);
    const QChar current = text.at(index);
    if (isSeparator(previous))
        return true;
    return previous.isLower() && current.isUpper();
}

int scoreImpl(const QString &query, const QString &text, bool preferBasename) {
    if (query.isEmpty())
        return preferBasename ? 1 : 0;
    if (text.isEmpty())
        return -1;

    const int separator = text.lastIndexOf('/');
    const QString basename = separator >= 0 ? text.mid(separator + 1) : text;

    auto compute = [&query](const QString &haystack, const qint64 offset) {
        int score = 0;
        int queryIndex = 0;
        int lastMatch = -1;
        int consecutive = 0;
        bool firstMatch = true;
        for (int i = 0; i < haystack.size() && queryIndex < query.size(); ++i) {
            const QChar h = haystack.at(i);
            const QChar q = query.at(queryIndex);
            if (h.toLower() != q.toLower())
                continue;
            const int globalIndex = int(offset) + i;
            int points = 100;
            if (firstMatch) {
                points += 60;
                if (globalIndex == 0)
                    points += 80;
                firstMatch = false;
            }
            if (lastMatch == globalIndex - 1) {
                ++consecutive;
                points += 35 + consecutive * 10;
            } else {
                consecutive = 0;
                if (lastMatch >= 0)
                    points -= qMin(30, (globalIndex - lastMatch - 1) * 3);
            }
            if (isWordBoundary(haystack, i))
                points += 30;
            if (h == q)
                points += 8;
            score += points;
            lastMatch = globalIndex;
            ++queryIndex;
        }
        if (queryIndex != query.size())
            return -1;
        // Prefer matches that consume a larger proportion of shorter names.
        score += qMax(0, 40 - haystack.size());
        return score;
    };

    int best = compute(text, 0);
    if (preferBasename && !query.contains('/') && separator >= 0) {
        const int baseScore = compute(basename, separator + 1);
        if (baseScore > best)
            best = baseScore + 120;
    }
    return best;
}

QString urlForPath(const QString &path) {
    return QUrl::fromLocalFile(path).toString();
}
}

int fuzzyScore(const QString &query, const QString &text) {
    return scoreImpl(query, text, false);
}

int fuzzyPathScore(const QString &query, const QString &relativePath) {
    return scoreImpl(query, relativePath, true);
}

QVariantList rankQuickOpenFiles(const QString &root, const QStringList &relativePaths,
                                const QString &query, int limit) {
    struct Ranked {
        int score;
        int index;
        QString relative;
        QString absolute;
    };
    QVector<Ranked> ranked;
    ranked.reserve(relativePaths.size());
    const QString trimmed = query.trimmed();
    for (int i = 0; i < relativePaths.size(); ++i) {
        const QString &relative = relativePaths.at(i);
        const int score = fuzzyPathScore(trimmed, relative);
        if (trimmed.isEmpty() || score >= 0)
            ranked.append({score, i, relative, QDir(root).filePath(relative)});
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const Ranked &left, const Ranked &right) {
        if (left.score != right.score)
            return left.score > right.score;
        return left.relative.size() < right.relative.size();
    });
    QVariantList results;
    const int count = limit > 0 ? qMin(limit, ranked.size()) : ranked.size();
    results.reserve(count);
    for (int i = 0; i < count; ++i) {
        const Ranked &entry = ranked.at(i);
        const QFileInfo info(entry.relative);
        QVariantMap map;
        map.insert("path", entry.absolute);
        map.insert("url", urlForPath(entry.absolute));
        map.insert("relativePath", entry.relative);
        map.insert("name", info.fileName());
        map.insert("description", info.path() == "." ? QString() : info.path());
        map.insert("score", entry.score);
        map.insert("index", entry.index);
        results.append(map);
    }
    return results;
}

QVariantList searchWorkspaceSymbols(const QString &root, const QStringList &files,
                                    const QString &query, int limit,
                                    const QHash<QString, QString> &openTexts) {
    struct RankedSymbol {
        int score;
        NoxiumSymbol symbol;
        QString path;
        QString relativePath;
        int order;
    };
    QVector<RankedSymbol> ranked;
    const QString trimmed = query.trimmed();
    int order = 0;
    for (const QString &file : files) {
        const QString absolute = QFileInfo(file).absoluteFilePath();
        QString text;
        const auto open = openTexts.constFind(absolute);
        if (open != openTexts.constEnd()) {
            text = open.value();
        } else {
            QFile handle(absolute);
            if (!handle.open(QIODevice::ReadOnly | QIODevice::Text))
                continue;
            text = QString::fromUtf8(handle.readAll());
        }
        const QString relative = QDir(root).relativeFilePath(absolute);
        for (const NoxiumSymbol &symbol : analyzeNoxium(text)) {
            if (symbol.kind != QLatin1String("function") && symbol.kind != QLatin1String("struct")
                && symbol.kind != QLatin1String("owner") && symbol.kind != QLatin1String("type")
                && symbol.kind != QLatin1String("constant") && symbol.kind != QLatin1String("module"))
                continue;
            int score = 0;
            if (!trimmed.isEmpty()) {
                score = fuzzyScore(trimmed, symbol.name);
                if (score < 0 && !symbol.parent.isEmpty()) {
                    const int qualified = fuzzyScore(trimmed, symbol.parent + "." + symbol.name);
                    if (qualified >= 0)
                        score = qualified - 10;
                }
                if (score < 0)
                    continue;
                if (symbol.name.compare(trimmed, Qt::CaseInsensitive) == 0)
                    score += 400;
                else if (symbol.name.startsWith(trimmed, Qt::CaseInsensitive))
                    score += 180;
            }
            QVariantMap map;
            map.insert("name", symbol.name);
            map.insert("kind", symbol.kind);
            map.insert("line", symbol.line);
            map.insert("column", symbol.column);
            map.insert("endColumn", symbol.endColumn);
            map.insert("detail", symbol.detail);
            map.insert("signature", symbol.signature);
            map.insert("parent", symbol.parent);
            map.insert("path", absolute);
            map.insert("relativePath", relative);
            map.insert("label", symbol.parent.isEmpty() ? symbol.name : symbol.parent + "." + symbol.name);
            map.insert("description", relative);
            map.insert("score", score);
            map.insert("order", order++);
            ranked.append({score, symbol, absolute, relative, order});
        }
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const RankedSymbol &left, const RankedSymbol &right) {
        if (left.score != right.score)
            return left.score > right.score;
        if (left.relativePath != right.relativePath)
            return left.relativePath < right.relativePath;
        return left.symbol.line < right.symbol.line;
    });
    QVariantList results;
    const int count = limit > 0 ? qMin(limit, ranked.size()) : ranked.size();
    results.reserve(count);
    for (int i = 0; i < count; ++i) {
        const RankedSymbol &entry = ranked.at(i);
        const NoxiumSymbol &symbol = entry.symbol;
        QVariantMap map;
        map.insert("name", symbol.name);
        map.insert("kind", symbol.kind);
        map.insert("line", symbol.line);
        map.insert("column", symbol.column);
        map.insert("endColumn", symbol.endColumn);
        map.insert("detail", symbol.detail);
        map.insert("signature", symbol.signature);
        map.insert("parent", symbol.parent);
        map.insert("path", entry.path);
        map.insert("relativePath", entry.relativePath);
        map.insert("label", symbol.parent.isEmpty() ? symbol.name : symbol.parent + "." + symbol.name);
        map.insert("description", entry.relativePath + ":" + QString::number(symbol.line));
        map.insert("score", entry.score);
        results.append(map);
    }
    return results;
}
