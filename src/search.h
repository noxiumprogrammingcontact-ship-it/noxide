#pragma once

#include <QRegularExpression>
#include <QString>
#include <QVector>

struct SearchOptions {
    bool regex = false;
    bool caseSensitive = false;
    bool wholeWord = false;
};

struct SearchMatch {
    int start = 0;
    int end = 0;
    int line = 1;
    int column = 1;
    QString lineText;
    QString matchText;
};

struct TextSearchResult {
    QString error;
    QVector<SearchMatch> matches;
    bool isValid() const { return error.isEmpty(); }
};

// Compiles the user query into a regular expression honoring the options.
// Returns an invalid QRegularExpression and fills error on bad input.
QRegularExpression compileSearchExpression(const QString &query, const SearchOptions &options, QString *error);

TextSearchResult searchText(const QString &text, const QString &query, const SearchOptions &options);

// Replaces every match in text; returns text unchanged when the query is
// empty or the expression is invalid. In regex mode the replacement supports
// $1/$0 backreferences and \n \t \\ escapes; otherwise it is literal.
QString replaceAllInText(const QString &text, const QString &query, const QString &replacement,
                         const SearchOptions &options, int *replacements = nullptr, QString *error = nullptr);

// Expands the replacement for the match starting at `start` (regex
// backreferences included). Returns whether a match was found.
bool replacementAtMatch(const QString &text, int start, const QString &query, const QString &replacement,
                        const SearchOptions &options, QString *expanded, QString *error = nullptr);

// Simple glob matcher supporting *, **, ? and comma-separated patterns.
bool matchesSearchGlob(const QString &globList, const QString &relativePath);
bool looksBinary(const QByteArray &data);
