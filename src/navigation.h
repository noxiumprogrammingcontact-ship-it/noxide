#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>

// Fuzzy matching and symbol search helpers used by the quick-open palette,
// go-to-line, and go-to-symbol navigation.
int fuzzyScore(const QString &query, const QString &text);

// Returns the score for a file path query. When the query has no slash, the
// basename is weighted more heavily so "mn" finds "src/main.nox".
int fuzzyPathScore(const QString &query, const QString &relativePath);

// Ranks a list of relative file paths for the given query. Each result is a
// map with path, relativePath, name, description, score, and index (position
// in the original list).
QVariantList rankQuickOpenFiles(const QString &root, const QStringList &relativePaths,
                                const QString &query, int limit = 50);

// Scans Noxium files under root for symbols and returns ranked matches.
// openTexts maps absolute paths to unsaved buffer contents so unsaved edits
// are reflected in symbol navigation.
QVariantList searchWorkspaceSymbols(const QString &root, const QStringList &files,
                                    const QString &query, int limit,
                                    const QHash<QString, QString> &openTexts = {});
