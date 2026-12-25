#include "diff.h"

#include <QStringList>
#include <algorithm>

namespace {
QStringList splitLines(const QString &text) {
    QStringList lines = text.split('\n');
    if (text.endsWith('\n'))
        lines.removeLast();
    if (lines.size() == 1 && lines.first().isEmpty() && text.isEmpty())
        return {};
    for (QString &line : lines) {
        if (line.endsWith('\r'))
            line.chop(1);
    }
    return lines;
}
}

QVector<DiffLine> diffLines(const QString &oldText, const QString &newText, int context) {
    if (oldText == newText) {
        QVector<DiffLine> identical;
        if (context < 0) {
            const QStringList lines = splitLines(oldText);
            identical.reserve(lines.size());
            for (int i = 0; i < lines.size(); ++i)
                identical.append({DiffLine::Context, i + 1, i + 1, lines.at(i)});
        }
        return identical;
    }

    const QStringList oldLines = splitLines(oldText);
    const QStringList newLines = splitLines(newText);
    const int oldCount = oldLines.size();
    const int newCount = newLines.size();

    int prefix = 0;
    while (prefix < oldCount && prefix < newCount && oldLines.at(prefix) == newLines.at(prefix))
        ++prefix;
    int suffix = 0;
    while (suffix < oldCount - prefix && suffix < newCount - prefix
           && oldLines.at(oldCount - 1 - suffix) == newLines.at(newCount - 1 - suffix))
        ++suffix;

    const int oldMid = oldCount - prefix - suffix;
    const int newMid = newCount - prefix - suffix;
    QVector<DiffLine> middle;
    const qint64 cells = qint64(oldMid + 1) * qint64(newMid + 1);
    if (cells > 3000000) {
        // Too large for a full LCS table: treat the middle as replaced.
        for (int i = 0; i < oldMid; ++i)
            middle.append({DiffLine::Removed, prefix + i + 1, 0, oldLines.at(prefix + i)});
        for (int j = 0; j < newMid; ++j)
            middle.append({DiffLine::Added, 0, prefix + j + 1, newLines.at(prefix + j)});
    } else {
        QVector<quint32> table(cells, 0);
        const int width = newMid + 1;
        for (int i = oldMid - 1; i >= 0; --i) {
            for (int j = newMid - 1; j >= 0; --j) {
                if (oldLines.at(prefix + i) == newLines.at(prefix + j))
                    table[i * width + j] = table[(i + 1) * width + j + 1] + 1;
                else
                    table[i * width + j] = std::max(table[(i + 1) * width + j], table[i * width + j + 1]);
            }
        }
        int i = 0;
        int j = 0;
        while (i < oldMid && j < newMid) {
            if (oldLines.at(prefix + i) == newLines.at(prefix + j)) {
                middle.append({DiffLine::Context, prefix + i + 1, prefix + j + 1, oldLines.at(prefix + i)});
                ++i;
                ++j;
            } else if (table[(i + 1) * width + j] >= table[i * width + j + 1]) {
                middle.append({DiffLine::Removed, prefix + i + 1, 0, oldLines.at(prefix + i)});
                ++i;
            } else {
                middle.append({DiffLine::Added, 0, prefix + j + 1, newLines.at(prefix + j)});
                ++j;
            }
        }
        while (i < oldMid) {
            middle.append({DiffLine::Removed, prefix + i + 1, 0, oldLines.at(prefix + i)});
            ++i;
        }
        while (j < newMid) {
            middle.append({DiffLine::Added, 0, prefix + j + 1, newLines.at(prefix + j)});
            ++j;
        }
    }

    QVector<DiffLine> all;
    all.reserve(prefix + middle.size() + suffix);
    for (int i = 0; i < prefix; ++i)
        all.append({DiffLine::Context, i + 1, i + 1, oldLines.at(i)});
    for (const DiffLine &line : middle)
        all.append(line);
    for (int i = 0; i < suffix; ++i)
        all.append({DiffLine::Context, oldCount - suffix + i + 1, newCount - suffix + i + 1,
                    oldLines.at(oldCount - suffix + i)});

    if (context < 0)
        return all;

    // Keep changed lines and up to `context` equal lines around them.
    QVector<bool> keep(all.size(), false);
    for (int index = 0; index < all.size(); ++index) {
        if (all.at(index).kind == DiffLine::Context)
            continue;
        const int start = qMax(0, index - context);
        const int end = qMin(all.size() - 1, index + context);
        for (int k = start; k <= end; ++k)
            keep[k] = true;
    }
    QVector<DiffLine> filtered;
    int lastKept = -1;
    for (int index = 0; index < all.size(); ++index) {
        if (!keep.at(index))
            continue;
        if (lastKept >= 0 && index > lastKept + 1)
            filtered.append({DiffLine::Context, 0, 0, QStringLiteral("⋯")});
        filtered.append(all.at(index));
        lastKept = index;
    }
    return filtered;
}

int diffChangeCount(const QVector<DiffLine> &lines) {
    int count = 0;
    for (const DiffLine &line : lines) {
        if (line.kind != DiffLine::Context)
            ++count;
    }
    return count;
}
