#include "search.h"

#include <QRegularExpression>

namespace {
QString expandRegexReplacement(const QRegularExpressionMatch &match, const QString &replacement) {
    QString result;
    result.reserve(replacement.size());
    for (int i = 0; i < replacement.size(); ++i) {
        const QChar c = replacement.at(i);
        if (c == '\\' && i + 1 < replacement.size()) {
            const QChar next = replacement.at(++i);
            if (next == 'n')
                result += '\n';
            else if (next == 't')
                result += '\t';
            else if (next == 'r')
                result += '\r';
            else if (next == '\\')
                result += '\\';
            else if (next == '$')
                result += '$';
            else
                result += next;
        } else if (c == '$' && i + 1 < replacement.size()) {
            if (replacement.at(i + 1) == '{') {
                const int close = replacement.indexOf('}', i + 2);
                if (close > i + 2) {
                    bool ok = false;
                    const int group = replacement.mid(i + 2, close - i - 2).toInt(&ok);
                    if (ok) {
                        result += match.captured(group);
                        i = close;
                        continue;
                    }
                }
            } else if (replacement.at(i + 1).isDigit()) {
                int group = replacement.at(i + 1).digitValue();
                int consumed = 1;
                if (i + 2 < replacement.size() && replacement.at(i + 2).isDigit()) {
                    const int two = group * 10 + replacement.at(i + 2).digitValue();
                    if (two < match.capturedTexts().size()) {
                        group = two;
                        consumed = 2;
                    }
                }
                result += match.captured(group);
                i += consumed;
                continue;
            } else {
                result += c;
            }
        } else {
            result += c;
        }
    }
    return result;
}

bool globToRegex(const QString &pattern, QString &regexOut) {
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
    regexOut = regex;
    return true;
}

bool matchesSingleGlob(const QString &pattern, const QString &relativePath) {
    QString trimmed = pattern.trimmed();
    if (trimmed.isEmpty())
        return true;
    if (trimmed.startsWith("./"))
        trimmed.remove(0, 2);
    if (trimmed.startsWith('/'))
        trimmed.remove(0, 1);
    QStringList parts = trimmed.split('|');
    if (parts.size() == 1)
        parts = trimmed.split(',');
    if (parts.size() == 1 && !trimmed.contains('*') && !trimmed.contains('?')) {
        // Bare extension like "nox" or name fragment like "src".
        if (!trimmed.contains('.') && !trimmed.contains('/')) {
            const QString suffix = trimmed.startsWith('.') ? trimmed : QStringLiteral(".") + trimmed;
            if (relativePath.endsWith(suffix, Qt::CaseInsensitive))
                return true;
        }
        return relativePath.contains(trimmed, Qt::CaseInsensitive);
    }
    const QStringList regexPatterns = parts;
    for (const QString &raw : regexPatterns) {
        QString piece = raw.trimmed();
        if (piece.isEmpty())
            continue;
        const bool anchored = piece.startsWith('/');
        if (anchored)
            piece.remove(0, 1);
        const bool directoryPrefix = piece.endsWith('/');
        if (directoryPrefix)
            piece.chop(1);
        if (!piece.contains('/')) {
            // Pattern without a slash matches against the basename as well as
            // any path segment.
            QString regex;
            globToRegex(piece, regex);
            const QRegularExpression re(QStringLiteral("^(?:") + regex + QStringLiteral(")$"));
            const QStringList segments = relativePath.split('/');
            for (const QString &segment : segments) {
                if (re.match(segment).hasMatch())
                    return true;
            }
            continue;
        }
        QString regex;
        globToRegex(piece, regex);
        const QRegularExpression re(QStringLiteral("^(?:") + regex
                                    + (directoryPrefix ? QStringLiteral("(?:/.*)?") : QString())
                                    + QStringLiteral(")$"));
        if (re.match(relativePath).hasMatch())
            return true;
    }
    return false;
}
}

QRegularExpression compileSearchExpression(const QString &query, const SearchOptions &options, QString *error) {
    if (error)
        error->clear();
    if (query.isEmpty())
        return QRegularExpression();
    QString pattern = options.regex ? query : QRegularExpression::escape(query);
    if (options.wholeWord)
        pattern = QStringLiteral("(?<![A-Za-z0-9_])(?:") + pattern + QStringLiteral(")(?![A-Za-z0-9_])");
    QRegularExpression::PatternOptions flags = QRegularExpression::MultilineOption;
    if (!options.caseSensitive)
        flags |= QRegularExpression::CaseInsensitiveOption;
    QRegularExpression re(pattern, flags);
    if (!re.isValid() && error)
        *error = re.errorString();
    return re;
}

TextSearchResult searchText(const QString &text, const QString &query, const SearchOptions &options) {
    TextSearchResult result;
    if (query.isEmpty())
        return result;
    const QRegularExpression re = compileSearchExpression(query, options, &result.error);
    if (!re.isValid() || (options.regex && query.isEmpty()))
        return result;
    int line = 1;
    int lineStart = 0;
    int scanned = 0;
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const int start = match.capturedStart();
        const int end = match.capturedEnd();
        if (end <= start)
            continue;
        for (int i = scanned; i < start; ++i) {
            if (text.at(i) == '\n') {
                ++line;
                lineStart = i + 1;
            }
        }
        scanned = start;
        int lineEnd = text.indexOf('\n', start);
        if (lineEnd < 0)
            lineEnd = text.size();
        int textEnd = lineEnd;
        if (textEnd > lineStart && text.at(textEnd - 1) == '\r')
            --textEnd;
        SearchMatch entry;
        entry.start = start;
        entry.end = end;
        entry.line = line;
        entry.column = start - lineStart + 1;
        entry.lineText = text.mid(lineStart, textEnd - lineStart);
        entry.matchText = match.captured(0);
        result.matches.append(entry);
    }
    return result;
}

QString replaceAllInText(const QString &text, const QString &query, const QString &replacement,
                         const SearchOptions &options, int *replacements, QString *error) {
    if (replacements)
        *replacements = 0;
    if (error)
        error->clear();
    if (query.isEmpty())
        return text;
    const QRegularExpression re = compileSearchExpression(query, options, error);
    if (!re.isValid())
        return text;

    QString result;
    result.reserve(text.size());
    int count = 0;
    int lastEnd = 0;
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const int start = match.capturedStart();
        const int end = match.capturedEnd();
        if (end <= start)
            continue;
        result += text.mid(lastEnd, start - lastEnd);
        if (options.regex)
            result += expandRegexReplacement(match, replacement);
        else
            result += replacement;
        lastEnd = end;
        ++count;
    }
    result += text.mid(lastEnd);
    if (replacements)
        *replacements = count;
    return result;
}

bool replacementAtMatch(const QString &text, int start, const QString &query, const QString &replacement,
                        const SearchOptions &options, QString *expanded, QString *error) {
    if (error)
        error->clear();
    if (expanded)
        expanded->clear();
    if (query.isEmpty())
        return false;
    const QRegularExpression re = compileSearchExpression(query, options, error);
    if (!re.isValid())
        return false;
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        if (match.capturedStart() < start)
            continue;
        if (match.capturedStart() != start)
            return false;
        if (expanded)
            *expanded = options.regex ? expandRegexReplacement(match, replacement) : replacement;
        return true;
    }
    return false;
}

bool matchesSearchGlob(const QString &globList, const QString &relativePath) {
    if (globList.trimmed().isEmpty())
        return true;
    return matchesSingleGlob(globList, relativePath);
}

bool looksBinary(const QByteArray &data) {
    const int check = qMin(data.size(), 4096);
    for (int i = 0; i < check; ++i) {
        if (data.at(i) == '\0')
            return true;
    }
    return false;
}
