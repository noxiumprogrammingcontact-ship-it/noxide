#include "language.h"

#include <QChar>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

namespace {
QStringList splitList(const char *items) {
    return QString::fromLatin1(items).split(' ', Qt::SkipEmptyParts);
}

QString symbolSignature(const QString &text, int start, int end) {
    QString signature = text.mid(start, end - start).trimmed();
    signature.replace(QRegularExpression(R"(\s+)"), QStringLiteral(" "));
    return signature;
}

int findColumn(const QString &, int offsetInLine) {
    return qMax(0, offsetInLine) + 1;
}
}

QStringList noxiumKeywords() {
    return splitList("owner import use bring struct function f fn fnc paras params takes return returns gives type except none if else elif otherwise for each in while run var let set to attempt try handle catch rescue throw fail const types break continue and or not is yes no nothing define problem means fix end");
}

QStringList noxiumModules() {
    return splitList("c all io text math memory time characters convert data net microservices services quantum sentinel forge nexus pulse vault cosmos vision neural genesis noxmap noxchart webforge domain fs json env process path");
}

QStringList noxiumBuiltins() {
    return splitList(
        "map_make map_get map_set map_delete map_has map_keys map_values map_len map_merge remove_key "
        "printf print println show say ask print show_text read_line read_text_file write_text_file append_text_file file_exists format_text "
        "length_of_text join_text split_text trim_text find_text replace_text make_uppercase make_lowercase text_contains square_root_of power_of absolute_value round_down round_up smallest_of largest_of "
        "to_whole_number to_number to_text number_to_text text_to_number random_number random_up_to current_time_text current_timestamp sleep_for_milliseconds "
        "is_letter is_digit is_space is_uppercase_letter is_lowercase_letter length_of append_to_list keys_of values_of has_key contains_item range_from_to "
        "make_json read_json text_to_json microservice service_route service_start service_info service_health quantum_workers quantum_range vault_set vault_get pulse_log pulse_metric "
        "http_server http_start http_stop http_get http_post http_put http_delete http_json http_status safe_hash constant_time_equal safe_path change_to can_change_to type_of "
        "env_get env_set cwd args_list run_command get_environment_value assert panic len typeof str int float starts_with ends_with contains upper lower trim split join replace push pop keys values size count now exists exit");
}

static QStringList moduleMembers(const QString &module) {
    if (module == "noxmap" || module == "map") return splitList("make get set put has delete remove keys values len length merge");
    if (module == "io") return splitList("print show_text read_line read_text_file write_text_file append_text_file file_exists format_text printf print println show say ask");
    if (module == "text") return splitList("length_of_text join_text split_text trim_text find_text replace_text make_uppercase make_lowercase text_contains");
    if (module == "math") return splitList("square_root_of power_of absolute_value round_down round_up smallest_of largest_of");
    if (module == "memory" || module == "convert") return splitList("to_whole_number to_number to_text number_to_text text_to_number random_number random_up_to");
    if (module == "time") return splitList("current_time_text current_timestamp sleep_for_milliseconds");
    if (module == "data") return splitList("length_of append_to_list remove_key keys_of values_of has_key contains_item range_from_to make_json read_json text_to_json");
    if (module == "fs") return splitList("read read_text write write_text append append_text exists is_file is_dir mkdir remove delete list_dir read_dir size modified abs name");
    if (module == "json") return splitList("encode decode pretty read make parse text body reply json_text json_read json_body json_reply");
    if (module == "env") return splitList("get set cwd args");
    if (module == "process") return splitList("run cwd args env_get env_set");
    if (module == "types") return splitList("change_to can_change_to type_of");
    if (module == "characters") return splitList("is_letter is_digit is_space is_uppercase_letter is_lowercase_letter");
    if (module == "net") return splitList("http_server http_start http_stop http_get http_post http_put http_delete http_json http_status");
    if (module == "microservices" || module == "services" || module == "rest" || module == "api") return splitList("microservice service_route service_start service_info service_health make route start info health make_service start_service service_get service_post service_put service_delete make_api start_api stop_api api_get api_post api_put api_delete add_get_route add_post_route add_put_route add_delete_route get post put delete");
    if (module == "noxchart" || module == "chart" || module == "charts" || module == "datachart") return splitList("load_csv save_csv count_rows keep_rows_where sort_rows_by first_rows last_rows pick_columns column_values sum_column average_column group_sum make_bar_chart make_line_chart make_pie_chart make_scatter_chart");
    if (module == "webforge" || module == "web" || module == "wf") return splitList("make_web_app web_page web_api_get web_api_post web_api_put web_api_delete start_web_app");
    if (module == "domain") return splitList("use_domain web_link domain_info add_domain_host make_public_domain_config");
    if (module == "quantum") return splitList("quantum_workers quantum_range");
    if (module == "vault") return splitList("vault_set vault_get");
    if (module == "pulse") return splitList("pulse_log pulse_metric");
    if (module == "sentinel") return splitList("safe_hash constant_time_equal safe_path");
    if (module == "nexus" || module == "forge" || module == "cosmos" || module == "vision" || module == "neural" || module == "genesis") return QStringList();
    return QStringList();
}

QStringList noxiumTypes() {
    return splitList("int str string text bool boolean float number list array map object dict any nil none true false yes no True False None");
}

QStringList noxiumSnippetLabels() {
    return {"f\"main\"", "struct", "import c all", "if", "for", "while", "attempt", "function"};
}

QVector<NoxiumSymbol> analyzeNoxium(const QString &text) {
    QVector<NoxiumSymbol> symbols;
    const QStringList lines = text.split('\n');
    QRegularExpression ownerRe(R"(^\s*owner\s+([A-Za-z_][A-Za-z0-9_]*))");
    QRegularExpression structRe(R"(^\s*struct\s+([A-Za-z_][A-Za-z0-9_]*)([^{]*)\{?)");
    QRegularExpression fnRe(R"re(^\s*(?:f|fn|fnc)\s*"([^"]+)"\s*(.*)$)re");
    QRegularExpression classicFnRe(R"(^\s*(?:function|func|def)\s+([A-Za-z_][A-Za-z0-9_]*)\s*(.*)$)");
    bool inStruct = false;
    QString currentStruct;
    int structDepth = 0;

    for (int index = 0; index < lines.size(); ++index) {
        const QString &line = lines.at(index);
        const int lineNo = index + 1;
        const QString trimmed = line.trimmed();

        if (inStruct) {
            structDepth += line.count('{') - line.count('}');
            if (structDepth <= 0) {
                inStruct = false;
                currentStruct.clear();
                structDepth = 0;
            }
            if (trimmed.isEmpty() || trimmed.startsWith("//") || trimmed.startsWith("#"))
                continue;
            if (inStruct && !trimmed.contains('{') && !trimmed.contains('}') && !trimmed.contains(':')) {
                static const QRegularExpression fieldRe(R"(^([A-Za-z_][A-Za-z0-9_]*))");
                const auto match = fieldRe.match(trimmed);
                if (match.hasMatch()) {
                    NoxiumSymbol symbol;
                    symbol.name = match.captured(1);
                    symbol.kind = QStringLiteral("field");
                    symbol.parent = currentStruct;
                    symbol.line = lineNo;
                    symbol.column = findColumn(line, match.capturedStart(1));
                    symbol.endColumn = symbol.column + symbol.name.size();
                    symbol.detail = QStringLiteral("field of %1").arg(currentStruct);
                    symbols.append(symbol);
                }
                continue;
            }
        }

        auto ownerMatch = ownerRe.match(line);
        if (ownerMatch.hasMatch()) {
            NoxiumSymbol symbol;
            symbol.name = ownerMatch.captured(1);
            symbol.kind = QStringLiteral("module");
            symbol.line = lineNo;
            symbol.column = findColumn(line, ownerMatch.capturedStart(1));
            symbol.endColumn = symbol.column + symbol.name.size();
            symbol.signature = trimmed;
            symbol.detail = QStringLiteral("owner %1").arg(symbol.name);
            symbols.append(symbol);
            continue;
        }

        auto structMatch = structRe.match(line);
        if (structMatch.hasMatch()) {
            NoxiumSymbol symbol;
            symbol.name = structMatch.captured(1);
            symbol.kind = QStringLiteral("struct");
            symbol.line = lineNo;
            symbol.column = findColumn(line, structMatch.capturedStart(1));
            symbol.endColumn = symbol.column + symbol.name.size();
            symbol.signature = trimmed;
            symbol.detail = QStringLiteral("struct %1").arg(symbol.name);
            symbols.append(symbol);
            if (line.contains('{') && !line.contains('}')) {
                inStruct = true;
                currentStruct = symbol.name;
                structDepth = line.count('{') - line.count('}');
            } else if (!line.contains('{')) {
                inStruct = true;
                currentStruct = symbol.name;
                structDepth = 1;
            }
            continue;
        }

        auto fnMatch = fnRe.match(line);
        if (fnMatch.hasMatch()) {
            NoxiumSymbol symbol;
            symbol.name = fnMatch.captured(1);
            symbol.kind = QStringLiteral("function");
            const int quote = line.indexOf('"', line.indexOf(QRegularExpression(R"((?:f|fn|fnc))")));
            symbol.line = lineNo;
            symbol.column = quote >= 0 ? quote + 2 : 1;
            symbol.endColumn = symbol.column + symbol.name.size();
            symbol.signature = symbolSignature(line, line.indexOf(QRegularExpression(R"((?:f|fn|fnc))")), line.size());
            symbol.detail = symbol.signature;
            symbols.append(symbol);
            continue;
        }

        auto classicMatch = classicFnRe.match(line);
        if (classicMatch.hasMatch()) {
            NoxiumSymbol symbol;
            symbol.name = classicMatch.captured(1);
            symbol.kind = QStringLiteral("function");
            symbol.line = lineNo;
            symbol.column = findColumn(line, classicMatch.capturedStart(1));
            symbol.endColumn = symbol.column + symbol.name.size();
            symbol.signature = trimmed;
            symbol.detail = symbol.signature;
            symbols.append(symbol);
            continue;
        }
    }
    return symbols;
}

QVariantList noxiumCompletions(const QVector<NoxiumSymbol> &symbols, const QString &prefix) {
    // Module-aware: "io.sh" -> suggest io module members matching "sh".
    const int dot = prefix.lastIndexOf(QLatin1Char('.'));
    if (dot > 0) {
        const QString mod = prefix.left(dot).trimmed();
        const QString memberPrefix = prefix.mid(dot + 1).toLower();
        const QStringList members = moduleMembers(mod);
        QVariantList result;
        for (const QString &member : members) {
            if (!memberPrefix.isEmpty() && !member.toLower().startsWith(memberPrefix))
                continue;
            QVariantMap item;
            item.insert("label", member);
            item.insert("kind", "function");
            item.insert("detail", QStringLiteral("Noxium %1 member").arg(mod));
            item.insert("insertText", member);
            result.append(item);
        }
        if (!result.isEmpty())
            return result;
    }
    struct Candidate {
        QString label;
        QString kind;
        QString detail;
        QString insertText;
        int priority;
    };
    QVector<Candidate> candidates;
    auto add = [&](const QString &label, const QString &kind, const QString &detail, const QString &insertText, int priority) {
        candidates.append({label, kind, detail, insertText, priority});
    };

    for (const NoxiumSymbol &symbol : symbols) {
        add(symbol.name, symbol.kind, symbol.detail, symbol.name, symbol.kind == "function" ? 0 : 1);
    }
    add(QStringLiteral("f\"main\""), QStringLiteral("snippet"), QStringLiteral("Noxium main function snippet"),
        QStringLiteral("f\"main\" paras() {\n    \n}\n\nmain()\n"), 2);
    add(QStringLiteral("struct"), QStringLiteral("snippet"), QStringLiteral("Struct declaration"),
        QStringLiteral("struct Name {\n    field\n}\n"), 2);
    add(QStringLiteral("import c all"), QStringLiteral("snippet"), QStringLiteral("Import all Noxium modules"),
        QStringLiteral("import c all\n"), 2);
    add(QStringLiteral("if"), QStringLiteral("snippet"), QStringLiteral("If block"),
        QStringLiteral("if condition {\n    \n}\n"), 2);
    add(QStringLiteral("for"), QStringLiteral("snippet"), QStringLiteral("For-each loop"),
        QStringLiteral("for item in list {\n    \n}\n"), 2);
    add(QStringLiteral("while"), QStringLiteral("snippet"), QStringLiteral("While loop"),
        QStringLiteral("while condition {\n    \n}\n"), 2);
    add(QStringLiteral("attempt"), QStringLiteral("snippet"), QStringLiteral("Attempt/handle error block"),
        QStringLiteral("attempt {\n    \n} handle err {\n    \n}\n"), 2);
    add(QStringLiteral("function"), QStringLiteral("snippet"), QStringLiteral("Classic function declaration"),
        QStringLiteral("function name(params) {\n    \n}\n"), 2);
    add(QStringLiteral("\"... {expr} ...\""), QStringLiteral("snippet"), QStringLiteral("String interpolation"),
        QStringLiteral("\"total={total}\"\n"), 2);

    const QString lower = prefix.toLower();
    for (const QString &keyword : noxiumKeywords())
        add(keyword, QStringLiteral("keyword"), QStringLiteral("Noxium keyword"), keyword, 3);
    for (const QString &type : noxiumTypes())
        add(type, QStringLiteral("type"), QStringLiteral("Noxium type"), type, 4);
    for (const QString &module : noxiumModules())
        add(module, QStringLiteral("module"), QStringLiteral("Noxium module"), module, 5);
    for (const QString &builtin : noxiumBuiltins())
        add(builtin, QStringLiteral("function"), QStringLiteral("Noxium built-in"), builtin, 6);

    QVariantList result;
    QSet<QString> seen;
    std::sort(candidates.begin(), candidates.end(), [&](const Candidate &left, const Candidate &right) {
        if (left.priority != right.priority)
            return left.priority < right.priority;
        return left.label.localeAwareCompare(right.label) < 0;
    });
    for (const Candidate &candidate : candidates) {
        if (!lower.isEmpty() && !candidate.label.toLower().startsWith(lower))
            continue;
        const QString key = candidate.label + QLatin1Char('\n') + candidate.kind;
        if (seen.contains(key))
            continue;
        seen.insert(key);
        QVariantMap item;
        item.insert("label", candidate.label);
        item.insert("kind", candidate.kind);
        item.insert("detail", candidate.detail);
        item.insert("insertText", candidate.insertText);
        result.append(item);
        if (result.size() >= 120)
            break;
    }
    return result;
}

bool isIdentifierChar(QChar c) {
    return c.isLetterOrNumber() || c == '_';
}

int identifierStart(const QString &text, int position) {
    int start = qBound(0, position, text.size());
    while (start > 0 && isIdentifierChar(text.at(start - 1)))
        --start;
    return start;
}

QString identifierAt(const QString &text, int position) {
    if (text.isEmpty())
        return {};
    int pos = qBound(0, position, text.size());
    if (pos == text.size() || !isIdentifierChar(text.at(pos))) {
        if (pos > 0 && isIdentifierChar(text.at(pos - 1)))
            --pos;
        else
            return {};
    }
    int start = pos;
    while (start > 0 && isIdentifierChar(text.at(start - 1)))
        --start;
    int end = pos;
    while (end < text.size() && isIdentifierChar(text.at(end)))
        ++end;
    return text.mid(start, end - start);
}

int bracketMatch(const QString &text, int position) {
    if (text.isEmpty())
        return -1;
    int pos = qBound(0, position, text.size());
    auto isOpen = [](QChar c) { return c == '{' || c == '(' || c == '['; };
    auto isClose = [](QChar c) { return c == '}' || c == ')' || c == ']'; };
    auto mate = [](QChar c) -> QChar {
        if (c == '{') return '}';
        if (c == '}') return '{';
        if (c == '(') return ')';
        if (c == ')') return '(';
        if (c == '[') return ']';
        if (c == ']') return '[';
        return {};
    };
    int index = -1;
    bool opening = false;
    if (pos < text.size() && (isOpen(text.at(pos)) || isClose(text.at(pos)))) {
        index = pos;
        opening = isOpen(text.at(index));
    } else if (pos > 0 && (isOpen(text.at(pos - 1)) || isClose(text.at(pos - 1)))) {
        index = pos - 1;
        opening = isOpen(text.at(index));
    } else {
        return -1;
    }
    const QChar match = mate(text.at(index));
    int depth = 0;
    if (opening) {
        for (int i = index; i < text.size(); ++i) {
            if (text.at(i) == text.at(index))
                ++depth;
            else if (text.at(i) == match && --depth == 0)
                return i;
        }
    } else {
        for (int i = index; i >= 0; --i) {
            if (text.at(i) == text.at(index))
                ++depth;
            else if (text.at(i) == match && --depth == 0)
                return i;
        }
    }
    return -1;
}

int offsetForLineColumn(const QString &text, int line, int column) {
    line = qMax(1, line);
    column = qMax(1, column);
    int offset = 0;
    int currentLine = 1;
    while (currentLine < line && offset < text.size()) {
        const int newline = text.indexOf('\n', offset);
        if (newline < 0)
            return text.size();
        offset = newline + 1;
        ++currentLine;
    }
    int lineEnd = text.indexOf('\n', offset);
    if (lineEnd < 0)
        lineEnd = text.size();
    return qBound(offset, offset + column - 1, lineEnd);
}

void lineColumnForOffset(const QString &text, int offset, int &line, int &column) {
    offset = qBound(0, offset, text.size());
    line = 1;
    int lineStart = 0;
    for (int i = 0; i < offset; ++i) {
        if (text.at(i) == '\n') {
            ++line;
            lineStart = i + 1;
        }
    }
    column = offset - lineStart + 1;
}

QString formatNoxium(const QString &text) {
    QStringList lines = text.split('\n');
    for (QString &line : lines) {
        while (!line.isEmpty() && (line.endsWith(' ') || line.endsWith('\t')))
            line.chop(1);
    }
    // Collapse runs of more than two blank lines, leaving a single final newline.
    QStringList cleaned;
    int blank = 0;
    for (const QString &line : lines) {
        if (line.trimmed().isEmpty()) {
            ++blank;
            if (blank > 2)
                continue;
        } else {
            blank = 0;
        }
        cleaned.append(line);
    }
    while (!cleaned.isEmpty() && cleaned.last().isEmpty())
        cleaned.removeLast();
    QString result = cleaned.join('\n');
    if (!result.isEmpty())
        result += '\n';
    return result;
}

QString applyLineComment(const QString &text, int selectionStart, int selectionEnd, bool *commented) {
    selectionStart = qBound(0, selectionStart, text.size());
    selectionEnd = qBound(selectionStart, selectionEnd, text.size());
    int lineStart = text.lastIndexOf('\n', qMax(0, selectionStart - 1)) + 1;
    if (selectionStart > 0 && text.at(selectionStart - 1) == '\n')
        lineStart = selectionStart;
    int lineEnd = text.indexOf('\n', selectionEnd);
    if (lineEnd < 0)
        lineEnd = text.size();
    // Include the whole last line if the selection ends at its start.
    if (selectionEnd > selectionStart && selectionEnd > lineStart && text.at(selectionEnd - 1) == '\n')
        lineEnd = selectionEnd - 1;

    QString block = text.mid(lineStart, lineEnd - lineStart);
    const QStringList lines = block.split('\n');
    bool allCommented = true;
    for (const QString &line : lines) {
        if (!line.trimmed().isEmpty() && !line.trimmed().startsWith("//")) {
            allCommented = false;
            break;
        }
    }
    QStringList updated;
    for (const QString &line : lines) {
        if (allCommented) {
            const int indent = line.indexOf(QRegularExpression(R"(\S)"));
            if (indent >= 0 && line.mid(indent, 2) == "//") {
                int removeCount = 2;
                if (line.mid(indent + 2, 1) == " ")
                    ++removeCount;
                QString copy = line;
                copy.remove(indent, removeCount);
                updated.append(copy);
            } else {
                updated.append(line);
            }
        } else if (line.trimmed().isEmpty()) {
            updated.append(line);
        } else {
            const int indent = line.indexOf(QRegularExpression(R"(\S)"));
            QString copy = line;
            copy.insert(indent, "// ");
            updated.append(copy);
        }
    }
    if (commented)
        *commented = !allCommented;
    return text.left(lineStart) + updated.join('\n') + text.mid(lineEnd);
}
