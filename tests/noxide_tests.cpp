#include <QtTest>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QWheelEvent>

#include "backend.h"
#include "diff.h"
#include "language.h"
#include "search.h"
#include "theme.h"

class NoxideIdeTests : public QObject {
    Q_OBJECT

private slots:
    void backendStartsEmpty() {
        Backend backend;
        QVERIFY(backend.currentFile().isEmpty());
        QVERIFY(backend.editorText().isEmpty());
    }

    void backendOpensAndEditsFile() {
        QTemporaryDir dir;
        const QString path = dir.filePath("main.nox");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("owner main\n");
        file.close();

        Backend backend;
        backend.openFile(path);
        QCOMPARE(backend.currentFile(), QFileInfo(path).absoluteFilePath());
        QCOMPARE(backend.editorText(), QString("owner main\n"));
        backend.setEditorText("owner main\n\nmain()\n");
        QVERIFY(backend.dirty());
        backend.saveFile();
        QVERIFY(!backend.dirty());
        QFile saved(path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(saved.readAll()), QString("owner main\n\nmain()\n"));
    }

    void projectFilesAreDiscovered() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir("project"));
        const QString root = dir.filePath("project");
        QVERIFY(writeFile(root + "/nox.toml", "[package]\nname = \"demo\"\n"));
        QVERIFY(writeFile(root + "/main.nox", "main()\n"));
        Backend backend;
        backend.openFile(root + "/main.nox");
        QVERIFY(backend.projectFiles().contains(root + "/main.nox"));
        QVERIFY(backend.projectFiles().contains(root + "/nox.toml"));
    }

    void projectExplorerBuildsTreeWithFiltersAndIgnores() {
        QTemporaryDir dir;
        const QString root = dir.path();
        QVERIFY(QDir().mkpath(root + "/src/deep"));
        QVERIFY(QDir().mkpath(root + "/node_modules/pkg"));
        QVERIFY(QDir().mkpath(root + "/secret"));
        QVERIFY(writeFile(root + "/nox.toml", "[package]\nname = \"tree\"\n"));
        QVERIFY(writeFile(root + "/main.nox", "main()\n"));
        QVERIFY(writeFile(root + "/src/app.nox", "app\n"));
        QVERIFY(writeFile(root + "/src/deep/util.nox", "util\n"));
        QVERIFY(writeFile(root + "/node_modules/pkg/index.js", "x\n"));
        QVERIFY(writeFile(root + "/.hidden.nox", "hidden\n"));
        QVERIFY(writeFile(root + "/ignored.log", "log\n"));
        QVERIFY(writeFile(root + "/secret/private.nox", "secret\n"));
        QVERIFY(writeFile(root + "/.gitignore", "*.log\n"));
        QVERIFY(writeFile(root + "/.noxideignore", "secret/\n"));

        Backend backend;
        backend.openFile(root + "/main.nox");
        QCOMPARE(backend.projectRoot(), QFileInfo(root).absoluteFilePath());
        ProjectExplorer *explorer = backend.explorer();
        QVERIFY(explorer);
        QCOMPARE(explorer->root(), QFileInfo(root).absoluteFilePath());

        auto entryNamed = [explorer](const QString &name) {
            for (const QVariant &value : explorer->entries()) {
                const QVariantMap map = value.toMap();
                if (map.value("name").toString() == name)
                    return map;
            }
            return QVariantMap();
        };

        QVERIFY(!entryNamed("main.nox").isEmpty());
        // Noxide is Noxium-only: non-.nox files are not shown.
        QVERIFY(entryNamed("nox.toml").isEmpty());
        QVERIFY(!entryNamed("src").isEmpty());
        QVERIFY(entryNamed("app.nox").isEmpty());
        QVERIFY(entryNamed("node_modules").isEmpty());
        QVERIFY(entryNamed("secret").isEmpty());
        QVERIFY(entryNamed("ignored.log").isEmpty());
        QVERIFY(entryNamed(".hidden.nox").isEmpty());
        QVERIFY(explorer->isIgnored(root + "/ignored.log"));
        QVERIFY(explorer->isIgnored(root + "/secret/private.nox"));
        QVERIFY(!explorer->isIgnored(root + "/main.nox"));

        explorer->toggleDirectory(root + "/src");
        QVERIFY(!entryNamed("app.nox").isEmpty());
        QVERIFY(!entryNamed("deep").isEmpty());
        QVERIFY(entryNamed("util.nox").isEmpty());
        explorer->toggleDirectory(root + "/src/deep");
        QCOMPARE(entryNamed("util.nox").value("depth").toInt(), 2);
        QCOMPARE(entryNamed("util.nox").value("relativePath").toString(), QString("src/deep/util.nox"));

        explorer->setFilter("util");
        QVERIFY(!entryNamed("util.nox").isEmpty());
        QVERIFY(!entryNamed("src").isEmpty());
        QVERIFY(entryNamed("main.nox").isEmpty());
        QVERIFY(entryNamed("app.nox").isEmpty());
        explorer->setFilter("");
        QVERIFY(!entryNamed("main.nox").isEmpty());
        QVERIFY(!entryNamed("app.nox").isEmpty());

        explorer->setShowHidden(true);
        QVERIFY(!entryNamed(".hidden.nox").isEmpty());
    }

    void projectExplorerCreatesRenamesDeletesAndWatches() {
        QTemporaryDir dir;
        const QString root = dir.path();
        QVERIFY(writeFile(root + "/nox.toml", "[package]\nname = \"crud\"\n"));
        QVERIFY(writeFile(root + "/main.nox", "main()\n"));
        Backend backend;
        backend.openFile(root + "/main.nox");
        ProjectExplorer *explorer = backend.explorer();
        QCOMPARE(explorer->root(), QFileInfo(root).absoluteFilePath());

        QVERIFY(explorer->createFile("pkg/created.nox", "created\n"));
        QVERIFY(QFileInfo::exists(root + "/pkg/created.nox"));
        auto entryNamed = [explorer](const QString &name) {
            for (const QVariant &value : explorer->entries()) {
                const QVariantMap map = value.toMap();
                if (map.value("name").toString() == name)
                    return map;
            }
            return QVariantMap();
        };
        QVERIFY(!entryNamed("created.nox").isEmpty());
        QVERIFY(!explorer->createFile("pkg/created.nox", "duplicate"));
        QVERIFY(!explorer->createFile("../escape.nox", "bad"));
        QVERIFY(explorer->createDirectory("empty/sub"));
        QVERIFY(QFileInfo(root + "/empty/sub").isDir());
        QVERIFY(!entryNamed("sub").isEmpty());

        // Renaming an open file updates the open tab's path and title.
        backend.openFile(root + "/pkg/created.nox");
        const int docId = backend.currentDocumentId();
        QVERIFY(explorer->renameEntry(root + "/pkg/created.nox", "renamed.nox"));
        QVERIFY(!QFileInfo::exists(root + "/pkg/created.nox"));
        QVERIFY(QFileInfo::exists(root + "/pkg/renamed.nox"));
        QCOMPARE(backend.currentDocumentId(), docId);
        QCOMPARE(backend.currentFile(), QFileInfo(root + "/pkg/renamed.nox").absoluteFilePath());
        QCOMPARE(backend.currentDocumentTitle(), QString("renamed.nox"));
        QVERIFY(!entryNamed("renamed.nox").isEmpty());
        QVERIFY(entryNamed("created.nox").isEmpty());

        QVERIFY(explorer->deleteEntry(root + "/pkg"));
        QVERIFY(!QFileInfo::exists(root + "/pkg"));
        QVERIFY(entryNamed("pkg").isEmpty());
        QVERIFY(!explorer->deleteEntry(root + "/missing"));

        // The file watcher notices files created outside Noxide.
        QVERIFY(writeFile(root + "/external.nox", "external\n"));
        QTRY_VERIFY_WITH_TIMEOUT(!entryNamed("external.nox").isEmpty(), 3000);
    }

    void fuzzyNavigationFindsFilesLinesAndSymbols() {
        QTemporaryDir dir;
        const QString root = dir.path();
        QVERIFY(QDir().mkpath(root + "/src"));
        QVERIFY(QDir().mkpath(root + "/tests"));
        QVERIFY(writeFile(root + "/nox.toml", "[package]\nname = \"nav\"\n"));
        const QString mainFile = root + "/src/main.nox";
        const QString testFile = root + "/tests/test_main.nox";
        QVERIFY(writeFile(mainFile,
                         "owner Main\n"
                         "\n"
                         "struct Config {\n"
                         "    name\n"
                         "}\n"
                         "\n"
                         "f\"greet\" paras(name) {\n"
                         "    show_line(name)\n"
                         "}\n"
                         "\n"
                         "f\"main\" paras() {\n"
                         "    greet(\"world\")\n"
                         "}\n"
                         "\n"
                         "main()\n"));
        QVERIFY(writeFile(testFile,
                         "f\"helper\" paras(value) {\n"
                         "    return value\n"
                         "}\n"));

        Backend backend;
        backend.openFile(mainFile);
        QCOMPARE(backend.fuzzyScore("", "anything"), 0);
        QCOMPARE(backend.fuzzyScore("zzz", "main.nox"), -1);
        QVERIFY(backend.fuzzyScore("mn", "main.nox") >= 0);
        QVERIFY(backend.fuzzyScore("GREET", "greet") >= 0);

        const QVariantList files = backend.quickOpen("mn", 20);
        QVERIFY(!files.isEmpty());
        QCOMPARE(files.first().toMap().value("path").toString(), QFileInfo(mainFile).absoluteFilePath());
        QVERIFY(files.first().toMap().value("score").toInt() > 0);
        const QVariantList testFiles = backend.quickOpen("tmn", 20);
        QVERIFY(!testFiles.isEmpty());
        QVERIFY(testFiles.first().toMap().value("relativePath").toString().contains("test_main"));
        const QVariantList pathQuery = backend.quickOpen("tests/test", 20);
        QVERIFY(!pathQuery.isEmpty());
        QVERIFY(pathQuery.first().toMap().value("relativePath").toString().startsWith("tests/"));
        QVERIFY(backend.quickOpen("does-not-exist-xyz", 20).isEmpty());
        // Filtered query still respects ignore rules (node_modules excluded).
        QVERIFY(QDir().mkpath(root + "/node_modules/pkg"));
        QVERIFY(writeFile(root + "/node_modules/pkg/hidden.nox", "f \"hidden\"()\nend\n"));
        QVERIFY(backend.quickOpen("hidden", 20).isEmpty());

        const QVariantList docSymbols = backend.documentSymbols();
        bool foundGreet = false;
        bool foundConfig = false;
        bool foundMain = false;
        for (const QVariant &value : docSymbols) {
            const QVariantMap symbol = value.toMap();
            if (symbol.value("name").toString() == "greet") {
                foundGreet = true;
                QCOMPARE(symbol.value("kind").toString(), QString("function"));
                QCOMPARE(symbol.value("line").toInt(), 7);
                QVERIFY(symbol.value("signature").toString().contains("greet"));
            } else if (symbol.value("name").toString() == "Config") {
                foundConfig = true;
            } else if (symbol.value("name").toString() == "main") {
                foundMain = true;
            }
        }
        QVERIFY(foundGreet);
        QVERIFY(foundConfig);
        QVERIFY(foundMain);

        const QVariantList workspace = backend.workspaceSymbols("helper", 20);
        QVERIFY(!workspace.isEmpty());
        QCOMPARE(workspace.first().toMap().value("name").toString(), QString("helper"));
        QCOMPARE(workspace.first().toMap().value("path").toString(), QFileInfo(testFile).absoluteFilePath());
        QCOMPARE(workspace.first().toMap().value("line").toInt(), 1);

        // Unsaved edits are reflected in symbol search.
        backend.setEditorText(backend.editorText() + "\nf \"freshlyAdded\"()\n    return 1\nend\n");
        const QVariantList fresh = backend.workspaceSymbols("freshlyAdded", 20);
        QVERIFY(!fresh.isEmpty());
        QCOMPARE(fresh.first().toMap().value("path").toString(), QFileInfo(mainFile).absoluteFilePath());

        const int line = 12;
        const int column = 3;
        QVERIFY(backend.gotoLine(line, column));
        QCOMPARE(backend.cursorPosition(), offsetForLineColumn(backend.editorText(), line, column));
        QCOMPARE(backend.lineColumn().value("line").toInt(), line);
        QCOMPARE(backend.lineColumn().value("column").toInt(), column);
        QVERIFY(backend.gotoLine(9999, 9999));
        QVERIFY(backend.cursorPosition() <= backend.editorText().size());

        QVERIFY(backend.gotoOffset(2, 8));
        QCOMPARE(backend.selectionStart(), 2);
        QCOMPARE(backend.selectionEnd(), 8);

        // Go-to-symbol from another file opens that file and places cursor.
        QVERIFY(backend.gotoLocation(testFile, 1, 7));
        QCOMPARE(backend.currentFile(), QFileInfo(testFile).absoluteFilePath());
        QCOMPARE(backend.lineColumn().value("line").toInt(), 1);
        QCOMPARE(backend.lineColumn().value("column").toInt(), 7);
        QVERIFY(!backend.gotoLocation(root + "/missing.nox", 1, 1));
    }

    void quickOpenPaletteModeSwitches() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString a = ui.dir.filePath("nox.toml");
        const QString b = ui.dir.filePath("alpha.nox");
        QVERIFY(writeFile(a, "[package]\nname = \"palette\"\n"));
        QVERIFY(writeFile(b, "f \"alpha\"()\n    return 1\nend\n"));
        ui.backend.openFile(b);
        QCoreApplication::processEvents();

        QVERIFY(QMetaObject::invokeMethod(ui.window, "showPalette", Q_ARG(QVariant, QString())));
        QCoreApplication::processEvents();
        QCOMPARE(ui.window->property("paletteOpen").toBool(), true);
        auto *field = ui.window->findChild<QQuickItem *>("paletteField");
        QVERIFY(field);

        // Files mode: empty query lists project files, typing ranks.
        QVariantList results = ui.window->property("paletteResults").toList();
        QVERIFY(results.size() >= 1);
        field->setProperty("text", "alpha");
        QCoreApplication::processEvents();
        results = ui.window->property("paletteResults").toList();
        QVERIFY(!results.isEmpty());
        QCOMPARE(results.first().toMap().value("type").toString(), QString("file"));
        QVERIFY(results.first().toMap().value("label").toString().contains("alpha"));

        // Command mode uses fuzzy matching over command labels.
        field->setProperty("text", ">splt");
        QCoreApplication::processEvents();
        results = ui.window->property("paletteResults").toList();
        QVERIFY(!results.isEmpty());
        QVERIFY(results.first().toMap().value("label").toString().contains("Split"));

        // Symbol mode lists document symbols.
        field->setProperty("text", "@");
        QCoreApplication::processEvents();
        results = ui.window->property("paletteResults").toList();
        QVERIFY(!results.isEmpty());
        QCOMPARE(results.first().toMap().value("label").toString(), QString("alpha"));

        // Line mode accepts line:column.
        field->setProperty("text", ":2:3");
        QCoreApplication::processEvents();
        results = ui.window->property("paletteResults").toList();
        QVERIFY(!results.isEmpty());
        QCOMPARE(results.first().toMap().value("line").toInt(), 2);
        QCOMPARE(results.first().toMap().value("column").toInt(), 3);

        QVERIFY(QMetaObject::invokeMethod(ui.window, "acceptPalette", Q_ARG(QVariant, 0)));
        QCoreApplication::processEvents();
        QCOMPARE(ui.window->property("paletteOpen").toBool(), false);
        QVERIFY(ui.backend.cursorPosition() > 0);
    }

    void findAndReplaceInFileAndProject() {
        QTemporaryDir dir;
        const QString root = dir.path();
        QVERIFY(writeFile(root + "/nox.toml", "[package]\nname = \"search\"\n"));
        const QString mainFile = root + "/main.nox";
        const QString libFile = root + "/lib.nox";
        QVERIFY(writeFile(mainFile, "owner Main\nfoo foo foobar FOO\nvar x = foo(1)\n"));
        QVERIFY(writeFile(libFile, "f\"foo\" paras() {\n    return \"foo\"\n}\n"));
        QVERIFY(QDir().mkpath(root + "/node_modules/pkg"));
        QVERIFY(writeFile(root + "/node_modules/pkg/ignored.nox", "foo foo foo\n"));

        Backend backend;
        backend.openFile(mainFile);

        QVariantMap found = backend.findInFile("foo", false, true, false);
        QVERIFY(found.value("ok").toBool());
        QCOMPARE(found.value("count").toInt(), 4); // foo, foo, foobar, foo(1)
        QVariantList matches = found.value("matches").toList();
        QCOMPARE(matches.first().toMap().value("line").toInt(), 2);
        QCOMPARE(matches.first().toMap().value("column").toInt(), 1);
        QVERIFY(matches.first().toMap().value("lineText").toString().contains("foo foo foobar FOO"));

        // Case-insensitive adds FOO; whole-word removes foobar.
        QCOMPARE(backend.findInFile("foo", false, false, false).value("count").toInt(), 5);
        QCOMPARE(backend.findInFile("foo", false, true, true).value("count").toInt(), 3);
        QCOMPARE(backend.findInFile("foo", false, false, true).value("count").toInt(), 4);
        // Regex: identifiers followed by an opening paren.
        const QVariantMap regexFound = backend.findInFile("(\\w+)\\(", true, true, false);
        QVERIFY(regexFound.value("ok").toBool());
        QCOMPARE(regexFound.value("count").toInt(), 1);
        QCOMPARE(regexFound.value("matches").toList().first().toMap().value("matchText").toString(), QString("foo("));
        const QVariantMap invalid = backend.findInFile("[", true, false, false);
        QVERIFY(!invalid.value("ok").toBool());
        QVERIFY(!invalid.value("error").toString().isEmpty());
        QCOMPARE(backend.findInFile("", false, false, false).value("count").toInt(), 0);

        // Regex replace with backreferences and special replacement escapes.
        backend.setEditorText("foo(1) bar(22)");
        QVariantMap replaced = backend.replaceAllInFile("(\\w+)\\((\\d+)\\)", "$2:$1\\n", true, true, false);
        QVERIFY(replaced.value("ok").toBool());
        QCOMPARE(replaced.value("replacements").toInt(), 2);
        QCOMPARE(backend.editorText(), QString("1:foo\n 22:bar\n"));
        backend.undo();
        QCOMPARE(backend.editorText(), QString("foo(1) bar(22)"));
        backend.redo();
        QCOMPARE(backend.editorText(), QString("1:foo\n 22:bar\n"));
        // Invalid regex leaves the buffer untouched.
        QCOMPARE(backend.replaceAllInFile("[", "x", true, false, false).value("replacements").toInt(), 0);
        QCOMPARE(backend.editorText(), QString("1:foo\n 22:bar\n"));

        backend.setEditorText("alpha beta alpha");
        // Replace just the second match, using a regex capture.
        const QVariantMap second = backend.findInFile("a(lpha)", true, true, false);
        QCOMPARE(second.value("count").toInt(), 2);
        const QVariantMap match = second.value("matches").toList().at(1).toMap();
        QVERIFY(backend.replaceMatch(match.value("start").toInt(), match.value("end").toInt(),
                                     "a(lpha)", "[$1]", true, true, false));
        QCOMPARE(backend.editorText(), QString("alpha beta [lpha]"));
        QVERIFY(backend.replaceRange(0, 5, "ALPHA"));
        QCOMPARE(backend.editorText(), QString("ALPHA beta [lpha]"));
        QVERIFY(backend.replaceRange(-5, 9999, "x")); // out-of-range indices are clamped
        QCOMPARE(backend.editorText(), QString("x"));
        backend.setEditorText("main text");
        QVERIFY(!backend.replaceMatch(0, 4, "[", "x", true, false, false)); // invalid regex
        QCOMPARE(backend.editorText(), QString("main text"));

        backend.setEditorText("owner Main\nfoo foo foobar FOO\nvar x = foo(1)\n");
        const QVariantMap project = backend.searchInProject("foo", "", false, true, false, 100);
        QVERIFY(project.value("ok").toBool());
        QCOMPARE(project.value("fileCount").toInt(), 2); // node_modules ignored
        QCOMPARE(project.value("count").toInt(), 4 + 2);
        const QVariantMap globbed = backend.searchInProject("foo", "lib.nox", false, true, false, 100);
        QCOMPARE(globbed.value("fileCount").toInt(), 1);
        QCOMPARE(globbed.value("count").toInt(), 2);
        const QVariantMap noxOnly = backend.searchInProject("foo", "*.nox", false, false, true, 100);
        QCOMPARE(noxOnly.value("count").toInt(), 4 + 2);
        QVERIFY(!backend.searchInProject("[", "", true, false, false).value("ok").toBool());
        // Result limit sets the truncated flag.
        const QVariantMap limited = backend.searchInProject("foo", "", false, true, false, 2);
        QCOMPARE(limited.value("count").toInt(), 2);
        QVERIFY(limited.value("truncated").toBool());
    }

    void projectReplacePreviewAppliesSafely() {
        QTemporaryDir dir;
        const QString root = dir.path();
        QVERIFY(writeFile(root + "/nox.toml", "[package]\nname = \"replace\"\n"));
        const QString a = root + "/a.nox";
        const QString b = root + "/src/b.nox";
        QVERIFY(QDir().mkpath(root + "/src"));
        QVERIFY(writeFile(a, "old one\nkeep\nold two\n"));
        QVERIFY(writeFile(b, "f\"oldName\" paras() {\n    return \"old\"\n}\n"));

        Backend backend;
        backend.openFile(a);

        const QVariantMap preview = backend.previewProjectReplace("old", "new", "", false, true, false);
        QVERIFY(preview.value("ok").toBool());
        QCOMPARE(preview.value("totalReplacements").toInt(), 4);
        QCOMPARE(preview.value("fileCount").toInt(), 2);
        bool sawAdd = false;
        bool sawRemove = false;
        for (const QVariant &fileValue : preview.value("files").toList()) {
            for (const QVariant &changeValue : fileValue.toMap().value("changes").toList()) {
                const QVariantMap change = changeValue.toMap();
                if (change.value("kind").toString() == "add") {
                    sawAdd = true;
                    QVERIFY(change.value("text").toString().contains("new"));
                } else if (change.value("kind").toString() == "remove") {
                    sawRemove = true;
                    QVERIFY(change.value("text").toString().contains("old"));
                }
            }
        }
        QVERIFY(sawAdd);
        QVERIFY(sawRemove);
        // Preview never touches disk.
        QCOMPARE(readFile(a), QString("old one\nkeep\nold two\n"));
        QCOMPARE(readFile(b), QString("f\"oldName\" paras() {\n    return \"old\"\n}\n"));

        const QVariantMap applied = backend.applyProjectReplace("old", "new", "", false, true, false);
        QVERIFY(applied.value("ok").toBool());
        QCOMPARE(applied.value("totalReplacements").toInt(), 4);
        QCOMPARE(applied.value("changedFiles").toInt(), 2);
        QCOMPARE(readFile(a), QString("new one\nkeep\nnew two\n"));
        QCOMPARE(readFile(b), QString("f\"newName\" paras() {\n    return \"new\"\n}\n"));
        // The clean open tab follows the change and is not dirty.
        QCOMPARE(backend.editorText(), QString("new one\nkeep\nnew two\n"));
        QVERIFY(!backend.dirty());

        // A dirty open buffer is skipped instead of being clobbered.
        backend.setEditorText("new one\nkeep\nnew two\nlocal edit\n");
        backend.newFile();
        const QVariantMap skipped = backend.applyProjectReplace("new", "fresh", "", false, true, false);
        QVERIFY(skipped.value("ok").toBool());
        QCOMPARE(skipped.value("changedFiles").toInt(), 1);
        QCOMPARE(readFile(b), QString("f\"freshName\" paras() {\n    return \"fresh\"\n}\n"));
        QVERIFY(skipped.value("skippedDirty").toStringList().contains("a.nox"));
        backend.activateDocument(backend.documents().at(0).toMap().value("id").toInt());
        QVERIFY(backend.editorText().contains("local edit"));
        QVERIFY(backend.dirty());

        // Regex replacement and invalid regex handling.
        const QVariantMap regexPreview = backend.previewProjectReplace("(fresh)(\\w+)", "$2-$1", "src/*.nox", true, true, false);
        QVERIFY(regexPreview.value("ok").toBool());
        QCOMPARE(regexPreview.value("totalReplacements").toInt(), 1);
        const QVariantMap invalid = backend.previewProjectReplace("[", "x", "", true, false, false);
        QVERIFY(!invalid.value("ok").toBool());
        QVERIFY(!invalid.value("error").toString().isEmpty());
    }

    void lineDiffAndSearchGlobs() {
        const QVector<DiffLine> diff = diffLines("a\nb\nc\nd\ne\n", "a\nB\nc\nd\ne\nf\n", -1);
        QCOMPARE(diffChangeCount(diff), 3);
        int added = 0;
        int removed = 0;
        for (const DiffLine &line : diff) {
            if (line.kind == DiffLine::Added) {
                ++added;
                QVERIFY(line.newLine > 0);
                QCOMPARE(line.oldLine, 0);
            } else if (line.kind == DiffLine::Removed) {
                ++removed;
                QVERIFY(line.oldLine > 0);
                QCOMPARE(line.newLine, 0);
            }
        }
        QCOMPARE(added, 2);
        QCOMPARE(removed, 1);
        const QVector<DiffLine> filtered = diffLines(QString("1\n2\n3\n4\n5\n6\n7\n8\n"), QString("1\n2\n3\n4\nX\n6\n7\n8\n"), 1);
        QVERIFY(filtered.size() < diff.size() + 10);
        QVERIFY(filtered.size() >= 3);
        QVERIFY(diffLines("same\n", "same\n", -1).size() == 1);
        QVERIFY(diffLines("", "", -1).isEmpty());

        QVERIFY(matchesSearchGlob("", "src/main.nox"));
        QVERIFY(matchesSearchGlob("*.nox", "src/main.nox"));
        QVERIFY(!matchesSearchGlob("*.nox", "src/main.txt"));
        QVERIFY(matchesSearchGlob("src/*", "src/main.nox"));
        QVERIFY(!matchesSearchGlob("src/*", "tests/main.nox"));
        QVERIFY(matchesSearchGlob("src/**", "src/deep/main.nox"));
        QVERIFY(matchesSearchGlob("*.nox,*.toml", "nox.toml"));
        QVERIFY(matchesSearchGlob("nox", "src/main.nox"));
        QVERIFY(matchesSearchGlob("makefile", "src/makefile"));
        QVERIFY(looksBinary(QByteArray("abc\0def", 7)));
        QVERIFY(!looksBinary(QByteArray("plain text")));
    }

    void languageCompletionsKnowNoxmap() {
        const QVariantList completions = noxiumCompletions(QVector<NoxiumSymbol>(), QStringLiteral("noxmap."));
        QVERIFY(!completions.isEmpty());
        bool sawGet = false;
        bool sawSet = false;
        for (const QVariant &item : completions) {
            const QString label = item.toMap().value("label").toString();
            if (label == "get") sawGet = true;
            if (label == "set") sawSet = true;
        }
        QVERIFY(sawGet);
        QVERIFY(sawSet);
    }

    void languageCompletionsAreModuleAware() {
        const QVariantList completions = noxiumCompletions(QVector<NoxiumSymbol>(), QStringLiteral("io.pr"));
        QVERIFY(!completions.isEmpty());
        bool saw = false;
        for (const QVariant &item : completions) {
            const QVariantMap map = item.toMap();
            if (map.value("label").toString() == "print")
                saw = true;
        }
        QVERIFY(saw);
    }

    void languageCompletionsIncludeStringInterpolation() {
        const QVariantList completions = noxiumCompletions(QVector<NoxiumSymbol>(), QString());
        bool found = false;
        for (const QVariant &item : completions) {
            const QVariantMap map = item.toMap();
            if (map.value("label").toString() == QStringLiteral("\"... {expr} ...\"")) {
                found = true;
                QCOMPARE(map.value("kind").toString(), QStringLiteral("snippet"));
                QCOMPARE(map.value("insertText").toString(), QStringLiteral("\"total={total}\"\n"));
            }
        }
        QVERIFY(found);
    }

    void outlineAndBreadcrumbReflectSymbols() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString file = ui.dir.filePath("main.nox");
        QVERIFY(writeFile(file, "owner demo\n\nf \"alpha\" paras() {\n    return 1\n}\n\nf \"beta\" paras() {\n    return 2\n}\n"));
        ui.backend.openFile(file);
        QCoreApplication::processEvents();
        QVERIFY(QMetaObject::invokeMethod(ui.window, "refreshOutline"));
        QCoreApplication::processEvents();
        const QVariantList symbols = ui.window->property("outlineSymbols").toList();
        QVERIFY(symbols.size() >= 2);
        bool sawAlpha = false;
        bool sawBeta = false;
        for (const QVariant &item : symbols) {
            const QString name = item.toMap().value("name").toString();
            if (name == "alpha") sawAlpha = true;
            if (name == "beta") sawBeta = true;
        }
        QVERIFY(sawAlpha);
        QVERIFY(sawBeta);
        // Breadcrumb includes file name and updates with cursor line.
        QVERIFY(QMetaObject::invokeMethod(ui.window, "refreshBreadcrumb"));
        QCoreApplication::processEvents();
        const QString crumb = ui.window->property("breadcrumb").toString();
        QVERIFY(crumb.contains("main.nox"));
        ui.backend.gotoLine(4, 1);
        QCoreApplication::processEvents();
        QVERIFY(QMetaObject::invokeMethod(ui.window, "refreshBreadcrumb"));
        QCoreApplication::processEvents();
        const QString crumb2 = ui.window->property("breadcrumb").toString();
        QVERIFY(crumb2.contains("alpha"));
    }

    void editorFindReplaceBarAndProjectPreview() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString toml = ui.dir.filePath("nox.toml");
        const QString file = ui.dir.filePath("main.nox");
        QVERIFY(writeFile(toml, "[package]\nname = \"find\"\n"));
        QVERIFY(writeFile(file, "foo one\nfoo two\nfoo three\n"));
        ui.backend.openFile(file);
        QCoreApplication::processEvents();

        QVERIFY(QMetaObject::invokeMethod(ui.window, "openFind", Q_ARG(QVariant, false)));
        QCoreApplication::processEvents();
        QCOMPARE(ui.window->property("findBarOpen").toBool(), true);
        QCOMPARE(ui.window->property("findReplaceOpen").toBool(), false);
        auto *findField = ui.window->findChild<QQuickItem *>("findField");
        QVERIFY(findField);
        QCOMPARE(findField->property("text").toString(), QString());
        findField->setProperty("text", "foo");
        QCoreApplication::processEvents();
        QCOMPARE(ui.window->property("findMatches").toList().size(), 3);
        QVERIFY(ui.window->property("findStatus").toString().contains("of 3"));
        // Programmatic selection jumps to the current match.
        QCOMPARE(ui.backend.selectionEnd() - ui.backend.selectionStart(), 3);
        const int firstStart = ui.backend.selectionStart();
        QVERIFY(QMetaObject::invokeMethod(ui.window, "findNext", Q_ARG(QVariant, 1)));
        QCoreApplication::processEvents();
        QVERIFY(ui.backend.selectionStart() > firstStart);

        QVERIFY(QMetaObject::invokeMethod(ui.window, "openFind", Q_ARG(QVariant, true)));
        QCoreApplication::processEvents();
        QCOMPARE(ui.window->property("findReplaceOpen").toBool(), true);
        auto *replaceField = ui.window->findChild<QQuickItem *>("replaceField");
        QVERIFY(replaceField);
        replaceField->setProperty("text", "bar");
        QCoreApplication::processEvents();
        QVERIFY(QMetaObject::invokeMethod(ui.window, "replaceAllInFileAction"));
        QCoreApplication::processEvents();
        QCOMPARE(ui.backend.editorText(), QString("bar one\nbar two\nbar three\n"));
        QVERIFY(ui.backend.dirty());
        ui.backend.saveFile();

        // Project-wide search and replace preview.
        QVERIFY(QMetaObject::invokeMethod(ui.window, "openProjectSearch"));
        QCoreApplication::processEvents();
        QCOMPARE(ui.window->property("sidebarMode").toString(), QString("search"));
        auto *projectField = ui.window->findChild<QQuickItem *>("projectSearchField");
        QVERIFY(projectField);
        projectField->setProperty("text", "bar");
        QVERIFY(QMetaObject::invokeMethod(ui.window, "runProjectSearch"));
        QCoreApplication::processEvents();
        QCOMPARE(ui.window->property("projectSearchResults").toMap().value("count").toInt(), 3);
        QVERIFY(QMetaObject::invokeMethod(ui.window, "requestProjectReplacePreview"));
        QCoreApplication::processEvents();
        QCOMPARE(ui.window->property("replacePreviewOpen").toBool(), true);
        QVERIFY(ui.window->property("replacePreviewRows").toList().size() > 0);
        QCOMPARE(readFile(file), QString("bar one\nbar two\nbar three\n"));

        auto *replaceInput = ui.window->findChild<QQuickItem *>("projectReplaceField");
        QVERIFY(replaceInput);
        replaceInput->setProperty("text", "baz");
        QVERIFY(QMetaObject::invokeMethod(ui.window, "requestProjectReplacePreview"));
        QCoreApplication::processEvents();
        QVERIFY(QMetaObject::invokeMethod(ui.window, "applyProjectReplacement"));
        QCoreApplication::processEvents();
        QCOMPARE(ui.window->property("replacePreviewOpen").toBool(), false);
        QCOMPARE(readFile(file), QString("baz one\nbaz two\nbaz three\n"));
        QCOMPARE(ui.backend.editorText(), QString("baz one\nbaz two\nbaz three\n"));
        QVERIFY(!ui.backend.dirty());

        QVERIFY(QMetaObject::invokeMethod(ui.window, "closeFind"));
        QCoreApplication::processEvents();
        QCOMPARE(ui.window->property("findBarOpen").toBool(), false);
    }

    void backendToggleLineComment() {
        QTemporaryDir dir;
        const QString path = dir.filePath("main.nox");
        QVERIFY(writeFile(path, "var x = 1\nshow_line(\"hi\")\n"));
        Backend backend;
        backend.openFile(path);
        // Cursor on the second line, at its start.
        backend.setCursorState(12, 12, 12);
        QVERIFY(QMetaObject::invokeMethod(&backend, "toggleLineComment"));
        QCOMPARE(backend.editorText(), QString("var x = 1\n// show_line(\"hi\")\n"));
        QVERIFY(backend.dirty());
        // Toggling again removes the comment.
        QVERIFY(QMetaObject::invokeMethod(&backend, "toggleLineComment"));
        QCOMPARE(backend.editorText(), QString("var x = 1\nshow_line(\"hi\")\n"));
        // A line that already has a comment loses it.
        backend.setEditorText("var x = 1\n// show_line(\"hi\")\n");
        backend.setCursorState(12, 12, 12);
        QVERIFY(QMetaObject::invokeMethod(&backend, "toggleLineComment"));
        QCOMPARE(backend.editorText(), QString("var x = 1\nshow_line(\"hi\")\n"));
    }

    void backendStartsLspAndPublishesDiagnostics() {
        if (QStandardPaths::findExecutable("noxium").isEmpty()) {
            QSKIP("noxium executable not found");
            return;
        }
        QTemporaryDir dir;
        const QString root = dir.path();
        QVERIFY(writeFile(root + "/nox.toml", "[package]\nname = \"lsp\"\n"));
        const QString file = root + "/main.nox";
        QVERIFY(writeFile(file, "owner main\nf \"main\" paras() {\n    var x = \n}\nmain()\n"));
        Backend backend;
        backend.openFile(file);
        backend.startLsp();
        bool found = false;
        for (int i = 0; i < 50 && !found; ++i) {
            QCoreApplication::processEvents();
            QTest::qWait(10);
            const QVariantMap diagnostics = backend.lspDiagnostics();
            for (auto it = diagnostics.begin(); it != diagnostics.end(); ++it) {
                if (it.key() == QFileInfo(file).absoluteFilePath()) {
                    found = true;
                    QVERIFY(it.value().toList().size() > 0);
                    const QVariantMap diag = it.value().toList().first().toMap();
                    QVERIFY(!diag.value("message").toString().isEmpty());
                    QVERIFY(!diag.value("code").toString().isEmpty());
                }
            }
        }
        QVERIFY(found);
        backend.stopLsp();
    }

    void tasksIncludeNoxiumActions() {
        QTemporaryDir dir;
        const QString file = dir.filePath("main.nox");
        QVERIFY(writeFile(file, "owner main\nf\"main\" paras() { io.print(\"hi\") }\nmain()\n"));
        Backend backend;
        backend.openFile(file);
        const QVariantList tasks = backend.tasks();
        bool sawRun = false;
        for (const QVariant &v : tasks) {
            if (v.toMap().value("name").toString().contains("Noxium: Run")) sawRun = true;
        }
        QVERIFY(sawRun);
        QVERIFY(backend.terminal() != nullptr);
    }

    void lspFormatDocumentWorks() {
        if (QStandardPaths::findExecutable("noxium").isEmpty())
            QSKIP("noxium executable not found");
        QTemporaryDir dir;
        const QString file = dir.filePath("fmt.nox");
        QVERIFY(writeFile(file, "owner main   \n\nf\"main\" paras() {   \n    io.print(\"hi\")   \n}\nmain()   \n"));
        Backend backend;
        backend.openFile(file);
        backend.startLsp();
        // wait for lsp ready
        QTest::qWait(200);
        backend.formatDocument();
        bool formatted = false;
        for (int i = 0; i < 50 && !formatted; ++i) {
            QCoreApplication::processEvents();
            QTest::qWait(20);
            formatted = !backend.editorText().contains("   \n");
        }
        backend.stopLsp();
        QVERIFY(formatted);
        QVERIFY(backend.editorText().endsWith("\n"));
    }

    void wordWrapToggleAndRecovery() {
        QTemporaryDir dir;
        Backend backend;
        backend.setStateDirectory(dir.filePath("state"));
        QCOMPARE(backend.wordWrap(), false);
        backend.setWordWrap(true);
        QCOMPARE(backend.wordWrap(), true);

        const QString file = dir.filePath("draft.nox");
        QVERIFY(writeFile(file, "owner main\n"));
        backend.openFile(file);
        backend.setEditorText("owner main\nio.print(\"hi\")\n");
        backend.autosaveRecovery();
        QDir recovery(dir.filePath("state/recovery"));
        QVERIFY(recovery.exists());
        QVERIFY(!recovery.entryList(QStringList() << "*.json", QDir::Files).isEmpty());

        Backend restored;
        restored.setStateDirectory(dir.filePath("state"));
        QVERIFY(restored.restoreRecovery());
        QVERIFY(restored.documents().size() >= 1);
        QVERIFY(restored.editorText().contains("io.print"));
    }

    void problemsModelReflectsDiagnostics() {
        if (QStandardPaths::findExecutable("noxium").isEmpty())
            QSKIP("noxium executable not found");
        QTemporaryDir dir;
        const QString file = dir.filePath("bad.nox");
        QVERIFY(writeFile(file, "owner main\nf \"main\" paras() {\n    var x = \n}\nmain()\n"));
        Backend backend;
        backend.openFile(file);
        backend.startLsp();
        bool found = false;
        for (int i = 0; i < 50 && !found; ++i) {
            QCoreApplication::processEvents();
            QTest::qWait(10);
            found = backend.problems().size() > 0;
        }
        QVERIFY(found);
        const QVariantMap problem = backend.problems().first().toMap();
        QVERIFY(problem.value("file").toString().contains("bad.nox"));
        QVERIFY(!problem.value("message").toString().isEmpty());
        backend.stopLsp();
    }

    void actionRegistryCentralizesCommands() {
        Backend backend;
        const QVariantList infos = backend.actionInfos();
        QVERIFY(infos.size() >= 20);
        bool foundNew = false;
        bool foundToggleComment = false;
        bool foundUndo = false;
        for (const QVariant &item : infos) {
            const QVariantMap map = item.toMap();
            if (map.value("key").toString() == "new") {
                foundNew = true;
                QCOMPARE(map.value("shortcut").toString(), QString("Ctrl+N"));
            } else if (map.value("key").toString() == "edit.toggleComment") {
                foundToggleComment = true;
                QCOMPARE(map.value("shortcut").toString(), QString("Ctrl+/"));
            } else if (map.value("key").toString() == "undo") {
                foundUndo = true;
                QCOMPARE(map.value("shortcut").toString(), QString("Ctrl+Z"));
            }
        }
        QVERIFY(foundNew);
        QVERIFY(foundToggleComment);
        QVERIFY(foundUndo);
        // Keybindings are editable.
        QVERIFY(QMetaObject::invokeMethod(&backend, "setActionKeybinding", Q_ARG(QString, "new"), Q_ARG(QString, "Ctrl+Alt+N")));
        QCOMPARE(backend.actionKeybinding("new"), QString("Ctrl+Alt+N"));
        QVERIFY(backend.handleActionKey("Ctrl+Alt+N"));
        QVERIFY(!backend.handleActionKey("Ctrl+N"));
        // The command list reflects the new keybinding.
        bool sawNew = false;
        for (const QVariant &item : backend.actionInfos()) {
            const QVariantMap map = item.toMap();
            if (map.value("key").toString() == "new")
                sawNew = map.value("shortcut").toString() == "Ctrl+Alt+N";
        }
        QVERIFY(sawNew);
    }

    void documentsKeepIndependentTextAndDirtyState() {
        QTemporaryDir dir;
        const QString a = dir.filePath("a.nox");
        const QString b = dir.filePath("b.nox");
        QVERIFY(writeFile(a, "alpha\n"));
        QVERIFY(writeFile(b, "beta\n"));

        Backend backend;
        QCOMPARE(backend.documents().size(), 1);
        backend.openFile(a);
        const int idA = backend.currentDocumentId();
        QCOMPARE(backend.currentFile(), QFileInfo(a).absoluteFilePath());
        QCOMPARE(backend.documents().size(), 1);
        QCOMPARE(backend.editorText(), QString("alpha\n"));
        QVERIFY(!backend.dirty());

        backend.openFile(b);
        const int idB = backend.currentDocumentId();
        QVERIFY(idA != idB);
        QCOMPARE(backend.documents().size(), 2);
        backend.setEditorText("beta changed\n");
        QVERIFY(backend.dirty());

        // Clicking an already-open file switches to its tab instead of
        // reloading it or replacing the current tab.
        backend.openFile(a);
        QCOMPARE(backend.currentDocumentId(), idA);
        QCOMPARE(backend.editorText(), QString("alpha\n"));
        QVERIFY(!backend.dirty());
        backend.setEditorText("alpha changed\n");
        QVERIFY(backend.dirty());

        backend.activateDocument(idB);
        QCOMPARE(backend.currentDocumentId(), idB);
        QCOMPARE(backend.editorText(), QString("beta changed\n"));
        QVERIFY(backend.dirty());
        backend.activateDocument(idA);
        QCOMPARE(backend.currentDocumentId(), idA);
        QCOMPARE(backend.editorText(), QString("alpha changed\n"));
        QVERIFY(backend.dirty());
        QCOMPARE(backend.openFiles().size(), 2);
        QVERIFY(backend.openFiles().contains(QFileInfo(a).absoluteFilePath()));
        QVERIFY(backend.openFiles().contains(QFileInfo(b).absoluteFilePath()));
    }

    void reopeningOpenFileKeepsUnsavedEdits() {
        QTemporaryDir dir;
        const QString path = dir.filePath("main.nox");
        QVERIFY(writeFile(path, "original\n"));

        Backend backend;
        backend.openFile(path);
        const int id = backend.currentDocumentId();
        backend.setEditorText("unsaved\n");
        QVERIFY(backend.dirty());
        backend.openFile(path);
        QCOMPARE(backend.currentDocumentId(), id);
        QCOMPARE(backend.editorText(), QString("unsaved\n"));
        QVERIFY(backend.dirty());
        QCOMPARE(backend.documents().size(), 1);

        QFile onDisk(path);
        QVERIFY(onDisk.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(onDisk.readAll()), QString("original\n"));
    }

    void perDocumentUndoRedoAndDirtyTrackSavedText() {
        QTemporaryDir dir;
        const QString path = dir.filePath("main.nox");
        QVERIFY(writeFile(path, "one\n"));

        Backend backend;
        backend.openFile(path);
        QVERIFY(!backend.canUndo());
        QVERIFY(!backend.canRedo());
        backend.setEditorText("one\ntwo\n");
        QVERIFY(backend.canUndo());
        QVERIFY(!backend.canRedo());
        QVERIFY(backend.dirty());
        backend.setEditorText("one\ntwo\nthree\n");

        backend.undo();
        QCOMPARE(backend.editorText(), QString("one\ntwo\n"));
        QVERIFY(backend.dirty());
        backend.undo();
        QCOMPARE(backend.editorText(), QString("one\n"));
        QVERIFY(!backend.dirty());
        QVERIFY(!backend.canUndo());
        QVERIFY(backend.canRedo());

        backend.redo();
        QCOMPARE(backend.editorText(), QString("one\ntwo\n"));
        QVERIFY(backend.dirty());
        backend.saveFile();
        QVERIFY(!backend.dirty());
        QFile saved(path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(saved.readAll()), QString("one\ntwo\n"));

        // Undoing back to the text on disk makes the tab clean again.
        backend.setEditorText("edited\n");
        QVERIFY(backend.dirty());
        backend.undo();
        QCOMPARE(backend.editorText(), QString("one\ntwo\n"));
        QVERIFY(!backend.dirty());
        QVERIFY(backend.canRedo());

        // A new edit after an undo discards the abandoned redo branch.
        backend.setEditorText("fresh\n");
        QVERIFY(!backend.canRedo());
        backend.undo();
        QCOMPARE(backend.editorText(), QString("one\ntwo\n"));
        QVERIFY(!backend.dirty());
        backend.undo();
        QCOMPARE(backend.editorText(), QString("one\n"));
        QVERIFY(backend.canRedo());
    }

    void perDocumentUndoStackIsPreservedAcrossTabs() {
        QTemporaryDir dir;
        const QString path = dir.filePath("main.nox");
        QVERIFY(writeFile(path, "alpha\n"));

        Backend backend;
        backend.openFile(path);
        const int idA = backend.currentDocumentId();
        backend.setEditorText("alpha one\n");
        backend.setEditorText("alpha two\n");
        backend.newFile();
        const int idB = backend.currentDocumentId();
        QVERIFY(idB != idA);
        QVERIFY(backend.currentFile().isEmpty());
        QVERIFY(!backend.dirty());
        backend.setEditorText("draft one");
        backend.setEditorText("draft two");

        backend.activateDocument(idA);
        QCOMPARE(backend.editorText(), QString("alpha two\n"));
        backend.undo();
        QCOMPARE(backend.editorText(), QString("alpha one\n"));
        QVERIFY(backend.dirty());
        backend.undo();
        QCOMPARE(backend.editorText(), QString("alpha\n"));
        QVERIFY(!backend.dirty());
        QVERIFY(backend.canRedo());

        backend.activateDocument(idB);
        QCOMPARE(backend.editorText(), QString("draft two"));
        QVERIFY(backend.canUndo());
        backend.undo();
        QCOMPARE(backend.editorText(), QString("draft one"));
        backend.undo();
        QCOMPARE(backend.editorText(), QString());
        QVERIFY(!backend.dirty());
        QVERIFY(!backend.canUndo());
    }

    void cursorSelectionAndScrollArePerDocument() {
        QTemporaryDir dir;
        const QString a = dir.filePath("a.nox");
        const QString b = dir.filePath("b.nox");
        QVERIFY(writeFile(a, "abcdef\n"));
        QVERIFY(writeFile(b, "ghijkl\n"));

        Backend backend;
        backend.openFile(a);
        const int idA = backend.currentDocumentId();
        backend.setCursorState(3, 1, 4);
        backend.setScrollState(12, 34);
        QCOMPARE(backend.cursorPosition(), 3);
        QCOMPARE(backend.selectionStart(), 1);
        QCOMPARE(backend.selectionEnd(), 4);
        QCOMPARE(backend.scrollX(), 12.0);
        QCOMPARE(backend.scrollY(), 34.0);

        backend.openFile(b);
        const int idB = backend.currentDocumentId();
        QCOMPARE(backend.cursorPosition(), 0);
        QCOMPARE(backend.selectionStart(), 0);
        QCOMPARE(backend.selectionEnd(), 0);
        QCOMPARE(backend.scrollX(), 0.0);
        QCOMPARE(backend.scrollY(), 0.0);
        backend.setCursorState(2, 2, 2);

        backend.activateDocument(idA);
        QCOMPARE(backend.cursorPosition(), 3);
        QCOMPARE(backend.selectionStart(), 1);
        QCOMPARE(backend.selectionEnd(), 4);
        QCOMPARE(backend.scrollX(), 12.0);
        QCOMPARE(backend.scrollY(), 34.0);
        backend.activateDocument(idB);
        QCOMPARE(backend.cursorPosition(), 2);
        QCOMPARE(backend.selectionStart(), 2);
        QCOMPARE(backend.selectionEnd(), 2);
    }

    void closeAndSaveAsManageTabs() {
        QTemporaryDir dir;
        const QString a = dir.filePath("a.nox");
        QVERIFY(writeFile(a, "alpha\n"));

        Backend backend;
        backend.openFile(a);
        const int idA = backend.currentDocumentId();
        backend.setEditorText("unsaved alpha\n");
        backend.newFile();
        const int idB = backend.currentDocumentId();
        QVERIFY(idB != idA);
        backend.setEditorText("new draft");

        // Closing a background tab keeps the current document untouched.
        backend.closeFile(a);
        QCOMPARE(backend.documents().size(), 1);
        QCOMPARE(backend.currentDocumentId(), idB);
        QCOMPARE(backend.editorText(), QString("new draft"));
        QVERIFY(backend.dirty());

        const QString target = dir.filePath("draft.nox");
        QVERIFY(backend.saveFileAs(target));
        QCOMPARE(backend.currentFile(), QFileInfo(target).absoluteFilePath());
        QCOMPARE(backend.currentDocumentTitle(), QString("draft.nox"));
        QVERIFY(!backend.dirty());
        QVERIFY(backend.openFiles().contains(QFileInfo(target).absoluteFilePath()));
        QFile saved(target);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(saved.readAll()), QString("new draft"));

        backend.closeDocument(idB);
        QCOMPARE(backend.documents().size(), 0);
        QCOMPARE(backend.currentDocumentId(), -1);
        QVERIFY(backend.currentFile().isEmpty());
        QVERIFY(backend.editorText().isEmpty());
        QVERIFY(!backend.dirty());
    }

    void tabsCanBeReorderedAndClosedTogether() {
        QTemporaryDir dir;
        const QString a = dir.filePath("a.nox");
        const QString b = dir.filePath("b.nox");
        const QString c = dir.filePath("c.nox");
        QVERIFY(writeFile(a, "a\n"));
        QVERIFY(writeFile(b, "b\n"));
        QVERIFY(writeFile(c, "c\n"));

        Backend backend;
        backend.openFile(a);
        const int idA = backend.currentDocumentId();
        backend.openFile(b);
        const int idB = backend.currentDocumentId();
        backend.openFile(c);
        const int idC = backend.currentDocumentId();
        QCOMPARE(backend.documents().size(), 3);

        backend.moveDocument(0, 2);
        QCOMPARE(backend.documents().at(0).toMap().value("id").toInt(), idB);
        QCOMPARE(backend.documents().at(1).toMap().value("id").toInt(), idC);
        QCOMPARE(backend.documents().at(2).toMap().value("id").toInt(), idA);
        // Reordering tabs never changes which document is active.
        QCOMPARE(backend.currentDocumentId(), idC);
        QCOMPARE(backend.openFiles().at(0), QFileInfo(b).absoluteFilePath());
        QCOMPARE(backend.openFiles().at(2), QFileInfo(a).absoluteFilePath());

        backend.moveDocumentById(idC, 0);
        QCOMPARE(backend.documents().at(0).toMap().value("id").toInt(), idC);
        QCOMPARE(backend.currentDocumentId(), idC);

        backend.closeOtherDocuments(idB);
        QCOMPARE(backend.documents().size(), 1);
        QCOMPARE(backend.documents().at(0).toMap().value("id").toInt(), idB);
        QCOMPARE(backend.currentDocumentId(), idB);
        QCOMPARE(backend.editorText(), QString("b\n"));

        backend.newFile();
        QCOMPARE(backend.documents().size(), 2);
        backend.closeAllDocuments();
        QCOMPARE(backend.documents().size(), 0);
        QCOMPARE(backend.currentDocumentId(), -1);
        backend.setEditorText("fresh");
        QCOMPARE(backend.documents().size(), 1);
        QCOMPARE(backend.editorText(), QString("fresh"));
        QVERIFY(backend.dirty());
    }

    void splitViewEditsASecondDocument() {
        QTemporaryDir dir;
        const QString a = dir.filePath("a.nox");
        const QString b = dir.filePath("b.nox");
        QVERIFY(writeFile(a, "alpha\n"));
        QVERIFY(writeFile(b, "beta\n"));

        Backend backend;
        backend.openFile(a);
        const int idA = backend.currentDocumentId();
        QVERIFY(!backend.splitEnabled());
        backend.openSplit();
        QVERIFY(backend.splitEnabled());
        QCOMPARE(backend.documents().size(), 2);
        const int splitId = backend.splitDocumentId();
        QVERIFY(splitId != idA);
        QCOMPARE(backend.currentDocumentId(), idA);
        QCOMPARE(backend.splitText(), QString());
        QCOMPARE(backend.editorText(), QString("alpha\n"));

        backend.setSplitText("split draft");
        QCOMPARE(backend.splitText(), QString("split draft"));
        QVERIFY(backend.splitDirty());
        QCOMPARE(backend.editorText(), QString("alpha\n"));
        QVERIFY(!backend.dirty());
        backend.setSplitCursorState(4, 1, 4);
        backend.setSplitScrollState(9, 18);
        QCOMPARE(backend.splitCursorPosition(), 4);
        QCOMPARE(backend.splitSelectionStart(), 1);
        QCOMPARE(backend.splitSelectionEnd(), 4);
        QCOMPARE(backend.splitScrollX(), 9.0);
        QCOMPARE(backend.splitScrollY(), 18.0);

        // Undo in the split pane only touches its own document.
        backend.undoSplit();
        QCOMPARE(backend.splitText(), QString());
        QVERIFY(!backend.splitDirty());
        QCOMPARE(backend.editorText(), QString("alpha\n"));
        backend.redoSplit();
        QCOMPARE(backend.splitText(), QString("split draft"));

        backend.setSplitOrientation("vertical");
        QCOMPARE(backend.splitOrientation(), QString("vertical"));

        // Swapping panes makes the split document the primary one.
        backend.swapSplit();
        QCOMPARE(backend.currentDocumentId(), splitId);
        QCOMPARE(backend.editorText(), QString("split draft"));
        QCOMPARE(backend.splitDocumentId(), idA);
        QCOMPARE(backend.splitText(), QString("alpha\n"));

        // Opening another existing document in the secondary pane.
        backend.openFile(b);
        const int idB = backend.currentDocumentId();
        backend.openSplit(idA);
        QCOMPARE(backend.splitDocumentId(), idA);
        QCOMPARE(backend.currentDocumentId(), idB);
        backend.toggleSplit();
        QVERIFY(!backend.splitEnabled());
        QCOMPARE(backend.splitDocumentId(), -1);
        backend.toggleSplit();
        QVERIFY(backend.splitEnabled());
        QVERIFY(backend.splitDocumentId() != backend.currentDocumentId());
        backend.closeDocument(backend.splitDocumentId());
        QVERIFY(!backend.splitEnabled());
    }

    void sessionRestoresTabsCursorsAndSplit() {
        QTemporaryDir dir;
        QTemporaryDir state;
        const QString a = dir.filePath("a.nox");
        QVERIFY(writeFile(a, "alpha\n"));
        {
            Backend backend;
            backend.setStateDirectory(state.path());
            backend.openFile(a);
            const int idA = backend.currentDocumentId();
            backend.setEditorText("alpha unsaved\n");
            backend.setCursorState(6, 2, 6);
            backend.setScrollState(4, 80);
            backend.newFile();
            QVERIFY(backend.currentDocumentId() != idA);
            backend.setEditorText("draft body");
            backend.setCursorState(5, 5, 5);
            backend.setSplitOrientation("vertical");
            backend.openSplit(idA);
            QCOMPARE(backend.splitDocumentId(), idA);
            backend.setSplitScrollState(3, 60);
            QVERIFY(backend.saveSession());
            QVERIFY(QFileInfo::exists(backend.sessionPath()));

            Backend restored;
            restored.setStateDirectory(state.path());
            QVERIFY(restored.restoreSession());
            QCOMPARE(restored.documents().size(), 2);
            QCOMPARE(restored.currentDocumentId() != -1, true);
            const int restoredB = restored.currentDocumentId();
            QVERIFY(restoredB != idA); // ids are reassigned but structure remains
            QCOMPARE(restored.currentFile(), QString());
            QCOMPARE(restored.editorText(), QString("draft body"));
            QVERIFY(restored.dirty());
            QCOMPARE(restored.cursorPosition(), 5);
            QCOMPARE(restored.splitOrientation(), QString("vertical"));
            QVERIFY(restored.splitEnabled());
            QCOMPARE(restored.splitFile(), QFileInfo(a).absoluteFilePath());
            QCOMPARE(restored.splitText(), QString("alpha unsaved\n"));
            QVERIFY(restored.splitDirty());
            QCOMPARE(restored.splitSelectionStart(), 2);
            QCOMPARE(restored.splitSelectionEnd(), 6);
            QCOMPARE(restored.splitCursorPosition(), 6);
            QCOMPARE(restored.splitScrollY(), 60.0);

            restored.activateDocument(restored.splitDocumentId());
            QCOMPARE(restored.editorText(), QString("alpha unsaved\n"));
            QCOMPARE(restored.cursorPosition(), 6);
            QCOMPARE(restored.selectionStart(), 2);
            QCOMPARE(restored.selectionEnd(), 6);
            QCOMPARE(restored.scrollX(), 3.0);
            QCOMPARE(restored.scrollY(), 60.0);

            restored.clearSession();
            QVERIFY(!QFileInfo::exists(restored.sessionPath()));
        }
        // The session file only stored a snapshot; disk was untouched.
        QFile onDisk(a);
        QVERIFY(onDisk.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(onDisk.readAll()), QString("alpha\n"));
    }

    void editorSplitPaneSyncsAndSwaps() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString a = ui.dir.filePath("a.nox");
        QVERIFY(writeFile(a, "alpha\n"));
        ui.backend.openFile(a);
        QCoreApplication::processEvents();
        QCOMPARE(editorText(ui), QString("alpha\n"));

        ui.backend.toggleSplit();
        QCoreApplication::processEvents();
        auto *splitEditor = ui.window->findChild<QQuickItem *>("splitEditor");
        QVERIFY(splitEditor);
        QVERIFY(ui.backend.splitEnabled());
        QCOMPARE(splitEditor->property("text").toString(), QString());
        splitEditor->setProperty("text", "side draft");
        QCoreApplication::processEvents();
        QCOMPARE(ui.backend.splitText(), QString("side draft"));
        QVERIFY(ui.backend.splitDirty());
        QCOMPARE(editorText(ui), QString("alpha\n"));

        ui.backend.swapSplit();
        QCoreApplication::processEvents();
        QCOMPARE(editorText(ui), QString("side draft"));
        QCOMPARE(splitEditor->property("text").toString(), QString("alpha\n"));
        QCOMPARE(ui.backend.splitText(), QString("alpha\n"));
    }

    void editorPairsBracesWithShift() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString prefix = "f\"main\" paras() ";
        setEditor(ui, prefix, prefix.size());
        tapKey(ui.window, Qt::Key_BraceLeft, Qt::ShiftModifier, "{");
        QCOMPARE(editorText(ui), prefix + "{}");
        QCOMPARE(editorCursor(ui), prefix.size() + 1);
        QCOMPARE(ui.backend.editorText(), prefix + "{}");
        QVERIFY(ui.backend.dirty());
    }

    void editorSkipsTypedClosingBrace() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString text = "f\"main\" paras() {}";
        setEditor(ui, text, text.size() - 1);
        tapKey(ui.window, Qt::Key_BraceRight, Qt::ShiftModifier, "}");
        QCOMPARE(editorText(ui), text);
        QCOMPARE(editorCursor(ui), text.size());
    }

    void editorExpandsBracedBlockAndJumpsToCloser() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString text = "f\"main\" paras() {}";
        setEditor(ui, text, text.size() - 1);
        tapKey(ui.window, Qt::Key_Return, Qt::NoModifier, "\r");
        const QString expanded = "f\"main\" paras() {\n    \n}";
        QCOMPARE(editorText(ui), expanded);
        QCOMPARE(ui.backend.editorText(), expanded);
        const int middleLineEnd = expanded.indexOf("\n    \n") + 5;
        QCOMPARE(editorCursor(ui), middleLineEnd);

        // Typing a closer on the empty indented line uses the closer already
        // on the following line instead of inserting a duplicate.
        tapKey(ui.window, Qt::Key_BraceRight, Qt::ShiftModifier, "}");
        QCOMPARE(editorText(ui), expanded);
        QCOMPARE(ui.backend.editorText(), expanded);
        QCOMPARE(editorCursor(ui), expanded.lastIndexOf("}"));
    }

    void editorIndentsNestedBlocksAndDedents() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString prefix = "    f\"inner\" paras() ";
        setEditor(ui, prefix, prefix.size());
        tapKey(ui.window, Qt::Key_BraceLeft, Qt::ShiftModifier, "{");
        QCOMPARE(editorText(ui), prefix + "{}");
        tapKey(ui.window, Qt::Key_Return, Qt::NoModifier, "\r");
        const QString expanded = "    f\"inner\" paras() {\n        \n    }";
        QCOMPARE(editorText(ui), expanded);
        QCOMPARE(editorCursor(ui), expanded.indexOf("\n") + 1 + 8);

        // Backspace at indentation removes one four-space level.
        tapKey(ui.window, Qt::Key_Backspace, Qt::NoModifier, "\b");
        const QString dedented = "    f\"inner\" paras() {\n    \n    }";
        QCOMPARE(editorText(ui), dedented);
        QCOMPARE(editorCursor(ui), dedented.indexOf("\n") + 1 + 4);

        tapKey(ui.window, Qt::Key_BraceRight, Qt::ShiftModifier, "}");
        QCOMPARE(editorText(ui), dedented);
        QCOMPARE(editorCursor(ui), dedented.lastIndexOf("}"));
    }

    void editorWrapsSelectionWithPair() {
        EditorUi ui;
        QVERIFY(ui.ready());
        setEditor(ui, "value", 0);
        QVERIFY(QMetaObject::invokeMethod(ui.editor, "select", Q_ARG(int, 0), Q_ARG(int, 5)));
        QCoreApplication::processEvents();
        QCOMPARE(ui.editor->property("selectedText").toString(), QString("value"));
        tapKey(ui.window, Qt::Key_ParenLeft, Qt::ShiftModifier, "(");
        QCOMPARE(editorText(ui), "(value)");
        QCOMPARE(editorCursor(ui), 6);
        QCOMPARE(ui.editor->property("selectedText").toString(), QString());
        QCOMPARE(ui.backend.editorText(), QString("(value)"));
    }

    void editorPairsParensBracketsAndQuotes() {
        EditorUi ui;
        QVERIFY(ui.ready());
        setEditor(ui, "", 0);
        tapKey(ui.window, Qt::Key_ParenLeft, Qt::ShiftModifier, "(");
        QCOMPARE(editorText(ui), "()");
        QCOMPARE(editorCursor(ui), 1);
        tapKey(ui.window, Qt::Key_ParenRight, Qt::ShiftModifier, ")");
        QCOMPARE(editorText(ui), "()");
        QCOMPARE(editorCursor(ui), 2);

        setEditor(ui, "", 0);
        tapKey(ui.window, Qt::Key_BracketLeft, Qt::NoModifier, "[");
        QCOMPARE(editorText(ui), "[]");
        QCOMPARE(editorCursor(ui), 1);

        setEditor(ui, "", 0);
        tapKey(ui.window, Qt::Key_QuoteDbl, Qt::ShiftModifier, "\"");
        QCOMPARE(editorText(ui), "\"\"");
        QCOMPARE(editorCursor(ui), 1);
        tapKey(ui.window, Qt::Key_QuoteDbl, Qt::ShiftModifier, "\"");
        QCOMPARE(editorText(ui), "\"\"");
        QCOMPARE(editorCursor(ui), 2);
    }

    void editorScrollsVerticallyAndAlignsLineNumbers() {
        EditorUi ui;
        QVERIFY(ui.ready());
        QStringList lines;
        for (int i = 1; i <= 80; ++i)
            lines << QString("line %1").arg(i);
        const QString content = lines.join("\n");
        setEditor(ui, content, 0);
        QCoreApplication::processEvents();

        auto *flick = ui.window->findChild<QQuickItem *>("editorScroll");
        auto *gutter = ui.window->findChild<QQuickItem *>("lineNumbers");
        QVERIFY(flick);
        QVERIFY(gutter);
        const qreal viewportHeight = flick->height();
        QVERIFY(flick->property("contentHeight").toReal() > viewportHeight);
        QCOMPARE(flick->property("contentY").toReal(), 0.0);
        QCOMPARE(gutter->y(), 0.0);

        const QPointF center = flick->mapToScene(QPointF(flick->width() / 2, flick->height() / 2));
        sendWheel(ui.window, center, QPoint(0, -120), QPoint(0, -40));
        QTest::qWait(450);
        const qreal downY = flick->property("contentY").toReal();
        QVERIFY(downY > 0);
        QVERIFY(qAbs(gutter->y() + downY) < 0.5);

        sendWheel(ui.window, center, QPoint(0, 120), QPoint(0, 40));
        QTest::qWait(450);
        const qreal upY = flick->property("contentY").toReal();
        QVERIFY(upY < downY);
        QVERIFY(qAbs(gutter->y() + upY) < 0.5);

        // Moving the cursor past the viewport scrolls it into view.
        ui.editor->setProperty("cursorPosition", content.size());
        QCoreApplication::processEvents();
        const qreal cursorY = flick->property("contentY").toReal();
        QVERIFY(cursorY > upY);
        const QRectF cursor = ui.editor->property("cursorRectangle").toRectF();
        QVERIFY(cursor.y() >= cursorY - 0.5);
        QVERIFY(cursor.y() + cursor.height() <= cursorY + viewportHeight + 0.5);
        QVERIFY(qAbs(gutter->y() + cursorY) < 0.5);
    }

    void editorScrollsHorizontallyForLongLines() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString content = "var data = [" + QString(300, 'x') + "]";
        setEditor(ui, content, 0);
        QCoreApplication::processEvents();

        auto *flick = ui.window->findChild<QQuickItem *>("editorScroll");
        QVERIFY(flick);
        QVERIFY(flick->property("contentWidth").toReal() > flick->width());

        ui.editor->setProperty("cursorPosition", content.size());
        QCoreApplication::processEvents();
        const qreal cursorX = flick->property("contentX").toReal();
        const QRectF cursor = ui.editor->property("cursorRectangle").toRectF();
        QVERIFY(cursorX > 0);
        QVERIFY(cursor.x() >= cursorX - 0.5);
        QVERIFY(cursor.x() + cursor.width() <= cursorX + flick->width() + 0.5);
    }

    void editorDragSelectsTextInsteadOfFlicking() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString content = "alpha beta gamma\ndelta epsilon\n";
        setEditor(ui, content, 0);
        QCoreApplication::processEvents();

        auto *flick = ui.window->findChild<QQuickItem *>("editorScroll");
        QVERIFY(flick);
        auto editorPoint = [&](int position) {
            ui.editor->setProperty("cursorPosition", position);
            QCoreApplication::processEvents();
            const QRectF cursor = ui.editor->property("cursorRectangle").toRectF();
            return ui.editor->mapToScene(QPointF(cursor.x() + cursor.width() / 2,
                                                  cursor.y() + cursor.height() / 2)).toPoint();
        };
        const QPoint start = editorPoint(0);
        const QPoint middle = editorPoint(5);
        const QPoint end = editorPoint(10);
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(ui.window, middle);
        QTest::mouseMove(ui.window, end);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, end);
        QCoreApplication::processEvents();

        QVERIFY(ui.editor->property("selectedText").toString().contains("alpha"));
        QCOMPARE(flick->property("contentY").toReal(), 0.0);
        QCOMPARE(flick->property("contentX").toReal(), 0.0);
    }

    void editorTabsPreserveTextCursorAndUndo() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString a = ui.dir.filePath("a.nox");
        QVERIFY(writeFile(a, "alpha\n"));
        ui.backend.openFile(a);
        QCoreApplication::processEvents();
        const int idA = ui.backend.currentDocumentId();
        QCOMPARE(editorText(ui), QString("alpha\n"));

        setEditor(ui, "alpha\nmore\n", 5);
        QCOMPARE(editorText(ui), QString("alpha\nmore\n"));
        QCOMPARE(ui.backend.cursorPosition(), 5);
        QVERIFY(ui.backend.dirty());

        ui.backend.newFile();
        QCoreApplication::processEvents();
        const int idB = ui.backend.currentDocumentId();
        QVERIFY(idB != idA);
        QCOMPARE(editorText(ui), QString());
        QCOMPARE(editorCursor(ui), 0);
        setEditor(ui, "draft", 5);
        QCOMPARE(ui.backend.cursorPosition(), 5);
        QVERIFY(ui.backend.dirty());

        ui.backend.activateDocument(idA);
        QCoreApplication::processEvents();
        QCOMPARE(editorText(ui), QString("alpha\nmore\n"));
        QCOMPARE(editorCursor(ui), 5);
        QVERIFY(ui.backend.dirty());

        QTest::keyClick(ui.window, Qt::Key_Z, Qt::ControlModifier);
        QCoreApplication::processEvents();
        QCOMPARE(editorText(ui), QString("alpha\n"));
        QCOMPARE(ui.backend.editorText(), QString("alpha\n"));
        QCOMPARE(editorCursor(ui), 0);
        QVERIFY(!ui.backend.dirty());

        QTest::keyClick(ui.window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
        QCoreApplication::processEvents();
        QCOMPARE(editorText(ui), QString("alpha\nmore\n"));
        QCOMPARE(editorCursor(ui), 5);
        QVERIFY(ui.backend.dirty());
        QTest::keyClick(ui.window, Qt::Key_Z, Qt::ControlModifier);
        QCoreApplication::processEvents();
        QCOMPARE(editorText(ui), QString("alpha\n"));
        QVERIFY(!ui.backend.dirty());

        ui.backend.activateDocument(idB);
        QCoreApplication::processEvents();
        QCOMPARE(editorText(ui), QString("draft"));
        QCOMPARE(editorCursor(ui), 5);
        QVERIFY(ui.backend.dirty());
        QTest::keyClick(ui.window, Qt::Key_Z, Qt::ControlModifier);
        QCoreApplication::processEvents();
        QCOMPARE(editorText(ui), QString());
        QCOMPARE(ui.backend.editorText(), QString());
        QVERIFY(!ui.backend.dirty());
    }

    void editorRestoresSelectionOnTabSwitch() {
        EditorUi ui;
        QVERIFY(ui.ready());
        const QString a = ui.dir.filePath("a.nox");
        QVERIFY(writeFile(a, "alpha beta\n"));
        ui.backend.openFile(a);
        QCoreApplication::processEvents();
        const int idA = ui.backend.currentDocumentId();

        QVERIFY(QMetaObject::invokeMethod(ui.editor, "select", Q_ARG(int, 1), Q_ARG(int, 4)));
        QCoreApplication::processEvents();
        QCOMPARE(ui.editor->property("selectedText").toString(), QString("lph"));
        QCOMPARE(ui.backend.selectionStart(), 1);
        QCOMPARE(ui.backend.selectionEnd(), 4);

        ui.backend.newFile();
        QCoreApplication::processEvents();
        ui.backend.activateDocument(idA);
        QCoreApplication::processEvents();
        QCOMPARE(ui.editor->property("selectedText").toString(), QString("lph"));
        QCOMPARE(ui.editor->property("selectionStart").toInt(), 1);
        QCOMPARE(ui.editor->property("selectionEnd").toInt(), 4);

        // A backward selection keeps its active cursor end across tab switches.
        QVERIFY(QMetaObject::invokeMethod(ui.editor, "select", Q_ARG(int, 4), Q_ARG(int, 1)));
        QCoreApplication::processEvents();
        QCOMPARE(ui.backend.cursorPosition(), 1);
        QCOMPARE(ui.backend.selectionStart(), 1);
        QCOMPARE(ui.backend.selectionEnd(), 4);
        ui.backend.newFile();
        QCoreApplication::processEvents();
        ui.backend.activateDocument(idA);
        QCoreApplication::processEvents();
        QCOMPARE(ui.editor->property("selectedText").toString(), QString("lph"));
        QCOMPARE(ui.editor->property("selectionStart").toInt(), 1);
        QCOMPARE(ui.editor->property("selectionEnd").toInt(), 4);
        QCOMPARE(ui.editor->property("cursorPosition").toInt(), 1);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QVERIFY(!theme.light());
    }

private:
    inline static quint64 wheelTimestamp = 0;

    struct EditorUi {
        explicit EditorUi() : theme(dir.path()) {
            engine.rootContext()->setContextProperty("theme", &theme);
            engine.rootContext()->setContextProperty("backend", &backend);
            engine.load(QUrl("qrc:/Main.qml"));
            window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
            if (!window)
                return;
            window->show();
            editor = window->findChild<QQuickItem *>("editor");
            if (!editor)
                return;
            editor->forceActiveFocus();
            QCoreApplication::processEvents();
        }

        bool ready() {
            if (!window || !editor)
                return false;
            QCoreApplication::processEvents();
            if (!editor->hasActiveFocus())
                window->requestActivate();
            QTest::qWait(50);
            return editor->hasActiveFocus();
        }

        QTemporaryDir dir;
        Theme theme;
        Backend backend;
        QQmlApplicationEngine engine;
        QQuickWindow *window = nullptr;
        QQuickItem *editor = nullptr;
    };

    static QString editorText(const EditorUi &ui) {
        return ui.editor->property("text").toString();
    }

    static int editorCursor(const EditorUi &ui) {
        return ui.editor->property("cursorPosition").toInt();
    }

    static void setEditor(EditorUi &ui, const QString &text, int cursor) {
        ui.backend.setEditorText(text);
        QCoreApplication::processEvents();
        ui.editor->setProperty("cursorPosition", cursor);
        QCoreApplication::processEvents();
    }

    static void tapKey(QWindow *window, int key, Qt::KeyboardModifiers modifiers, const QString &text) {
        QKeyEvent press(QEvent::KeyPress, key, modifiers, text);
        QCoreApplication::sendEvent(window, &press);
        QKeyEvent release(QEvent::KeyRelease, key, modifiers, text);
        QCoreApplication::sendEvent(window, &release);
        QCoreApplication::processEvents();
    }

    static void sendWheel(QWindow *window, const QPointF &position, const QPoint &angleDelta, const QPoint &pixelDelta) {
        QWheelEvent event(position, window->mapToGlobal(position.toPoint()), pixelDelta, angleDelta,
                          Qt::NoButton, Qt::NoModifier, Qt::ScrollUpdate, false);
        event.setTimestamp(++wheelTimestamp);
        QCoreApplication::sendEvent(window, &event);
        QCoreApplication::processEvents();
    }

    static bool writeFile(const QString &path, const QByteArray &contents) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return false;
        return file.write(contents) == contents.size();
    }

    static QString readFile(const QString &path) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return QString();
        return QString::fromUtf8(file.readAll());
    }
};

QTEST_MAIN(NoxideIdeTests)
#include "noxide_tests.moc"
