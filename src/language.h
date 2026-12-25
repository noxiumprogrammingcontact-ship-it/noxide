#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>

struct NoxiumSymbol {
    QString name;
    QString kind;
    int line = 1;
    int column = 1;
    int endColumn = 1;
    QString detail;
    QString signature;
    QString parent;
};

QVector<NoxiumSymbol> analyzeNoxium(const QString &text);
QStringList noxiumKeywords();
QStringList noxiumModules();
QStringList noxiumBuiltins();
QStringList noxiumTypes();
QStringList noxiumSnippetLabels();
QVariantList noxiumCompletions(const QVector<NoxiumSymbol> &symbols, const QString &prefix);

QString identifierAt(const QString &text, int position);
int identifierStart(const QString &text, int position);
int bracketMatch(const QString &text, int position);
int offsetForLineColumn(const QString &text, int line, int column);
void lineColumnForOffset(const QString &text, int offset, int &line, int &column);
QString formatNoxium(const QString &text);
QString applyLineComment(const QString &text, int selectionStart, int selectionEnd, bool *commented);
