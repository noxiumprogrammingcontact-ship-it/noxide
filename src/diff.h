#pragma once

#include <QString>
#include <QVector>

struct DiffLine {
    enum Kind { Context, Added, Removed };
    Kind kind = Context;
    int oldLine = 0; // 1-based, 0 when the line does not exist on that side
    int newLine = 0;
    QString text;
};

// Line-based LCS diff. When context >= 0 only lines within `context` lines of
// a change are returned (plus every changed line). context < 0 returns all
// lines. Handles very large inputs by falling back to a whole-block replace.
QVector<DiffLine> diffLines(const QString &oldText, const QString &newText, int context = 3);

// Short helper returning the number of added + removed lines.
int diffChangeCount(const QVector<DiffLine> &lines);
