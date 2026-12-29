import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1280
    height: 820
    minimumWidth: 900
    minimumHeight: 560
    visible: true
    title: backend.currentDocumentId < 0 ? "Noxide IDE" : "Noxide — " + backend.currentDocumentTitle + (backend.dirty ? " ●" : "")
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    property bool syncingEditor: false
    property bool syncingSplit: false
    property bool paletteOpen: false
    property bool sidebarOpen: true
    property int editorFontSize: 14
    property bool draggingTab: false
    property int dragTabId: -1
    property int dragTabIndex: -1
    property string dragTabTitle: ""
    property real dragGhostX: 0
    property real dragGhostY: 0
    property string explorerSelectedPath: ""
    property bool explorerPromptOpen: false
    property string explorerPromptAction: ""
    property string explorerPromptTitle: ""
    property string explorerPromptText: ""
    property string explorerPromptPath: ""
    property bool deleteConfirmOpen: false
    property string sidebarMode: "explorer"
    property bool findBarOpen: false
    property bool findReplaceOpen: false
    property bool findCaseSensitive: false
    property bool findRegex: false
    property bool findWholeWord: false
    property var findMatches: []
    property int findIndex: -1
    property string findStatus: ""
    property var projectSearchResults: ({ ok: true, count: 0, fileCount: 0, matches: [], files: [] })
    property string projectSearchMessage: ""
    property var replacePreviewResult: ({ ok: true, totalReplacements: 0, files: [] })
    property var replacePreviewRows: []
    property bool replacePreviewOpen: false
    property var paletteResults: []
    property var outlineSymbols: []
    property string breadcrumb: ""
    property string bottomPanel: "output"

    function showPalette(prefix) {
        paletteOpen = true
        paletteField.text = prefix || ""
        refreshPalette()
        paletteField.forceActiveFocus()
        if (paletteField.text !== "")
            paletteField.cursorPosition = paletteField.text.length
    }

    function closePalette() {
        paletteOpen = false
        editor.forceActiveFocus()
    }

    function paletteMode() {
        const value = paletteField.text
        if (value.startsWith(">"))
            return "commands"
        if (value.startsWith(":"))
            return "line"
        if (value.startsWith("@"))
            return "symbols"
        if (value.startsWith("#"))
            return "workspaceSymbols"
        return "files"
    }

    function palettePlaceholder() {
        switch (paletteMode()) {
        case "commands": return qsTr("Type a command name…")
        case "line": return qsTr("Line number[:column]")
        case "symbols": return qsTr("Symbol in current file…")
        case "workspaceSymbols": return qsTr("Symbol in workspace…")
        default: return qsTr("Search files by name… (type > for commands, : for line, @ for symbols)")
        }
    }

    function refreshPalette() {
        if (!paletteOpen)
            return
        const mode = paletteMode()
        const raw = paletteField.text
        const query = (mode === "files") ? raw.trim() : raw.substring(1).trim()
        let results = []
        if (mode === "commands") {
            const commands = backend.actionInfos()
            for (let i = 0; i < commands.length; ++i) {
                const command = commands[i]
                const score = backend.fuzzyScore(query, command.label)
                if (query === "" || score >= 0)
                    results.push({ type: "command", key: command.key, label: command.label,
                                   description: command.category, shortcut: command.shortcut,
                                   score: query === "" ? 0 : score })
            }
            if (query !== "")
                results.sort(function(a, b) { return b.score - a.score })
        } else if (mode === "files") {
            const files = backend.quickOpen(query, 80)
            for (let i = 0; i < files.length; ++i) {
                const file = files[i]
                results.push({ type: "file", label: file.name, description: file.description,
                               path: file.path, line: 1, column: 1, score: file.score })
            }
        } else if (mode === "line") {
            const match = /^(\d+)(?::(\d+))?$/.exec(query)
            if (match) {
                const line = parseInt(match[1], 10)
                const column = match[2] ? parseInt(match[2], 10) : 1
                results.push({ type: "line", label: qsTr("Go to line %1, column %2").arg(line).arg(column),
                               line: line, column: column, description: qsTr("current file"), score: 0 })
            }
        } else if (mode === "symbols") {
            const symbols = backend.documentSymbols()
            for (let i = 0; i < symbols.length; ++i) {
                const symbol = symbols[i]
                const score = query === "" ? 0 : backend.fuzzyScore(query, symbol.parent === "" ? symbol.name : symbol.parent + "." + symbol.name)
                if (query === "" || score >= 0)
                    results.push({ type: "symbol", label: symbol.parent === "" ? symbol.name : symbol.parent + "." + symbol.name,
                                   description: symbol.kind + " · " + qsTr("line") + " " + symbol.line,
                                   line: symbol.line, column: symbol.column, score: score })
            }
        } else if (mode === "workspaceSymbols") {
            const symbols = backend.workspaceSymbols(query, 80)
            for (let i = 0; i < symbols.length; ++i) {
                const symbol = symbols[i]
                results.push({ type: "symbol", label: symbol.label, description: symbol.kind + " · " + symbol.description,
                               path: symbol.path, line: symbol.line, column: symbol.column, score: symbol.score })
            }
        }
        paletteResults = results
        paletteList.currentIndex = results.length > 0 ? 0 : -1
    }

    function runPaletteCommand(key) {
        switch (key) {
        case "toggleSidebar": sidebarOpen = !sidebarOpen; break
        case "zoomIn": editorFontSize = Math.min(30, editorFontSize + 1); break
        case "zoomOut": editorFontSize = Math.max(10, editorFontSize - 1); break
        case "zoomReset": editorFontSize = 14; break
        case "goToFile": Qt.callLater(function() { showPalette("") }); return
        case "goToLine": Qt.callLater(function() { showPalette(":") }); return
        case "goToSymbol": Qt.callLater(function() { showPalette("@") }); return
        case "goToWorkspaceSymbol": Qt.callLater(function() { showPalette("#") }); return
        default: backend.command(key); break
        }
    }

    function acceptPalette(index) {
        if (index < 0 || index >= paletteResults.length)
            return
        const item = paletteResults[index]
        if (item.type === "command") {
            closePalette()
            runPaletteCommand(item.key)
        } else if (item.type === "file" || item.type === "symbol") {
            backend.gotoLocation(item.path || "", item.line, item.column)
            closePalette()
        } else if (item.type === "line") {
            backend.gotoLine(item.line, item.column)
            closePalette()
        }
    }

    function refreshOutline() {
        outlineSymbols = backend.documentSymbols()
        refreshBreadcrumb()
    }

    function refreshBreadcrumb() {
        breadcrumb = breadcrumbText()
    }

    function breadcrumbText() {
        if (backend.currentFile === "")
            return backend.currentDocumentTitle
        const root = backend.projectRoot
        let rel = backend.currentFile
        if (root !== "" && rel.startsWith(root + "/"))
            rel = rel.substring(root.length + 1)
        const symbols = outlineSymbols
        let current = ""
        const line = backend.lineColumn().line || 1
        for (let i = 0; i < symbols.length; ++i) {
            if (symbols[i].line <= line)
                current = symbols[i].parent === "" ? symbols[i].name : symbols[i].parent + "." + symbols[i].name
        }
        return current === "" ? rel : rel + "  ›  " + current
    }

    function saveCursorState() {
        if (!syncingEditor)
            backend.setCursorState(editor.cursorPosition, editor.selectionStart, editor.selectionEnd)
    }

    function applyCursorFromBackend() {
        const wasSyncing = syncingEditor
        syncingEditor = true
        const cursor = backend.cursorPosition
        const start = backend.selectionStart
        const end = backend.selectionEnd
        if (start !== end) {
            // select() puts the cursor at the end; hand it the range backwards
            // when the saved cursor was at the selection's start.
            if (cursor === start)
                editor.select(end, start)
            else
                editor.select(start, end)
        } else {
            editor.deselect()
            if (editor.cursorPosition !== cursor)
                editor.cursorPosition = cursor
        }
        syncingEditor = wasSyncing
    }

    function restoreScrollFromBackend(documentId) {
        Qt.callLater(function() {
            if (backend.currentDocumentId !== documentId || syncingEditor)
                return
            syncingEditor = true
            editorScroll.contentX = backend.scrollX
            editorScroll.contentY = backend.scrollY
            syncingEditor = false
        })
    }

    function syncEditorFromBackend() {
        syncingEditor = true
        if (editor.text !== backend.editorText)
            editor.text = backend.editorText
        applyCursorFromBackend()
        syncingEditor = false
        restoreScrollFromBackend(backend.currentDocumentId)
    }

    function saveSplitCursorState() {
        if (!syncingSplit && backend.splitEnabled)
            backend.setSplitCursorState(splitEditor.cursorPosition, splitEditor.selectionStart, splitEditor.selectionEnd)
    }

    function applySplitCursorFromBackend() {
        const wasSyncing = syncingSplit
        syncingSplit = true
        const cursor = backend.splitCursorPosition
        const start = backend.splitSelectionStart
        const end = backend.splitSelectionEnd
        if (start !== end) {
            if (backend.splitDocumentId >= 0) {
                if (cursor === start)
                    splitEditor.select(end, start)
                else
                    splitEditor.select(start, end)
            }
        } else {
            splitEditor.deselect()
            if (splitEditor.cursorPosition !== cursor)
                splitEditor.cursorPosition = cursor
        }
        syncingSplit = wasSyncing
    }

    function restoreSplitScrollFromBackend(documentId) {
        Qt.callLater(function() {
            if (!backend.splitEnabled || backend.splitDocumentId !== documentId || syncingSplit)
                return
            syncingSplit = true
            splitScroll.contentX = backend.splitScrollX
            splitScroll.contentY = backend.splitScrollY
            syncingSplit = false
        })
    }

    function syncSplitEditorFromBackend() {
        if (!backend.splitEnabled)
            return
        syncingSplit = true
        if (splitEditor.text !== backend.splitText)
            splitEditor.text = backend.splitText
        applySplitCursorFromBackend()
        syncingSplit = false
        restoreSplitScrollFromBackend(backend.splitDocumentId)
    }

    function finishTabDrag(stripX) {
        if (!draggingTab)
            return
        draggingTab = false
        let target = dragTabIndex
        const tabs = tabStrip.children
        for (let i = 0; i < tabs.length; ++i) {
            const tab = tabs[i]
            if (!tab || tab.objectName !== "documentTab")
                continue
            if (stripX >= tab.x && stripX <= tab.x + tab.width) {
                target = tab.tabIndex
                break
            }
        }
        if (stripX < 0)
            target = 0
        else if (stripX > tabStrip.width)
            target = backend.documents.length - 1
        if (target >= 0 && target !== dragTabIndex)
            backend.moveDocumentById(dragTabId, target)
        dragTabId = -1
        dragTabIndex = -1
    }

    function openExplorerPrompt(action, title, defaultText, targetPath) {
        explorerPromptAction = action
        explorerPromptTitle = title
        explorerPromptText = defaultText
        explorerPromptPath = targetPath
        explorerPromptOpen = true
        explorerPromptField.text = defaultText
        explorerPromptField.forceActiveFocus()
        explorerPromptField.selectAll()
    }

    function submitExplorerPrompt() {
        const value = explorerPromptField.text.trim()
        if (value === "")
            return
        const root = backend.explorer.root
        if (explorerPromptAction === "newFile") {
            if (backend.explorer.createFile(value, "")) {
                const path = root + "/" + value
                explorerSelectedPath = path
                backend.openFile(path)
            }
        } else if (explorerPromptAction === "newFolder") {
            if (backend.explorer.createDirectory(value))
                explorerSelectedPath = root + "/" + value
        } else if (explorerPromptAction === "rename") {
            if (backend.explorer.renameEntry(explorerPromptPath, value)) {
                const target = value.indexOf("/") >= 0 ? root + "/" + value
                    : explorerPromptPath.substring(0, explorerPromptPath.lastIndexOf("/") + 1) + value
                explorerSelectedPath = target
            }
        }
        explorerPromptOpen = false
        editor.forceActiveFocus()
    }

    function deleteSelectedExplorerEntry() {
        if (explorerSelectedPath === "")
            return
        if (backend.explorer.deleteEntry(explorerSelectedPath))
            explorerSelectedPath = ""
        deleteConfirmOpen = false
    }

    function explorerPrefillDirectory() {
        if (explorerSelectedPath === "")
            return ""
        const info = backend.explorer.entries.find(function(entry) { return entry.path === explorerSelectedPath })
        if (!info)
            return ""
        const relative = info.relativePath
        return info.isDir ? relative + "/" : relative.substring(0, relative.lastIndexOf("/") + 1)
    }

    function openFind(replace) {
        if (!findBarOpen) {
            const start = backend.selectionStart
            const end = backend.selectionEnd
            const selected = start !== end ? backend.editorText.substring(start, end) : ""
            if (selected !== "" && selected.indexOf("\n") < 0 && selected.length < 200)
                findField.text = selected
        }
        findBarOpen = true
        findReplaceOpen = replace
        updateFind(true)
        findField.forceActiveFocus()
        findField.selectAll()
    }

    function closeFind() {
        findBarOpen = false
        findMatches = []
        findIndex = -1
        findStatus = ""
        editor.forceActiveFocus()
    }

    function selectFindMatch(index, sync = true) {
        if (index < 0 || index >= findMatches.length)
            return
        findIndex = index
        const match = findMatches[index]
        const wasSyncing = win.syncingEditor
        win.syncingEditor = true
        editor.select(match.start, match.end)
        win.syncingEditor = wasSyncing
        if (sync)
            backend.setCursorState(editor.cursorPosition, editor.selectionStart, editor.selectionEnd)
        findStatus = qsTr("%1 of %2").arg(index + 1).arg(findMatches.length)
    }

    function updateFind(resetIndex) {
        if (!findBarOpen)
            return
        const query = findField.text
        if (query === "") {
            findMatches = []
            findIndex = -1
            findStatus = ""
            return
        }
        const result = backend.findInFile(query, findRegex, findCaseSensitive, findWholeWord)
        if (!result.ok) {
            findMatches = []
            findIndex = -1
            findStatus = result.error
            return
        }
        findMatches = result.matches
        if (findMatches.length === 0) {
            findIndex = -1
            findStatus = qsTr("No results")
            return
        }
        if (resetIndex || findIndex < 0 || findIndex >= findMatches.length) {
            findIndex = 0
            if (resetIndex) {
                const cursor = backend.cursorPosition
                for (let i = 0; i < findMatches.length; ++i) {
                    if (findMatches[i].start >= cursor) {
                        findIndex = i
                        break
                    }
                }
            }
        }
        selectFindMatch(findIndex)
    }

    function findNext(direction) {
        if (!findBarOpen)
            return
        if (findMatches.length === 0)
            updateFind(true)
        if (findMatches.length === 0)
            return
        let next = findIndex + direction
        if (next < 0)
            next = findMatches.length - 1
        else if (next >= findMatches.length)
            next = 0
        selectFindMatch(next)
    }

    function replaceCurrentMatch() {
        if (findIndex < 0 || findIndex >= findMatches.length)
            return
        const match = findMatches[findIndex]
        backend.replaceMatch(match.start, match.end, findField.text, replaceField.text,
                             findRegex, findCaseSensitive, findWholeWord)
        updateFind(false)
    }

    function replaceAllInFileAction() {
        const result = backend.replaceAllInFile(findField.text, replaceField.text,
                                                findRegex, findCaseSensitive, findWholeWord)
        if (!result.ok) {
            findStatus = result.error
            return
        }
        const replaced = result.replacements
        updateFind(true)
        if (replaced > 0)
            findStatus = qsTr("Replaced %1").arg(replaced)
    }

    function openProjectSearch() {
        sidebarOpen = true
        sidebarMode = "search"
        Qt.callLater(function() {
            projectSearchField.forceActiveFocus()
            projectSearchField.selectAll()
        })
    }

    function runProjectSearch() {
        if (backend.projectRoot === "") {
            projectSearchMessage = qsTr("Open a project folder first")
            return
        }
        projectSearchResults = backend.searchInProject(projectSearchField.text, projectSearchGlob.text,
                                                       findRegex, findCaseSensitive, findWholeWord, 1000)
        if (!projectSearchResults.ok) {
            projectSearchMessage = projectSearchResults.error
        } else if (projectSearchResults.count === 0) {
            projectSearchMessage = qsTr("No results")
        } else {
            projectSearchMessage = qsTr("%1 results in %2 files")
                .arg(projectSearchResults.count).arg(projectSearchResults.fileCount)
                + (projectSearchResults.truncated ? qsTr(" (truncated)") : "")
        }
    }

    function requestProjectReplacePreview() {
        if (projectSearchField.text === "")
            return
        replacePreviewResult = backend.previewProjectReplace(projectSearchField.text, projectReplaceField.text,
                                                             projectSearchGlob.text, findRegex,
                                                             findCaseSensitive, findWholeWord)
        if (!replacePreviewResult.ok) {
            projectSearchMessage = replacePreviewResult.error
            return
        }
        if (replacePreviewResult.totalReplacements === 0) {
            projectSearchMessage = qsTr("No matches to replace")
            return
        }
        const rows = []
        const files = replacePreviewResult.files
        for (let i = 0; i < files.length; ++i) {
            const file = files[i]
            const changes = file.changes || []
            for (let j = 0; j < changes.length; ++j) {
                const change = changes[j]
                rows.push({
                    relativePath: file.relativePath,
                    showFile: j === 0,
                    kind: change.kind,
                    text: change.text,
                    oldLine: change.oldLine,
                    newLine: change.newLine
                })
            }
        }
        replacePreviewRows = rows
        replacePreviewOpen = true
    }

    function applyProjectReplacement() {
        const result = backend.applyProjectReplace(projectSearchField.text, projectReplaceField.text,
                                                   projectSearchGlob.text, findRegex,
                                                   findCaseSensitive, findWholeWord)
        replacePreviewOpen = false
        if (!result.ok) {
            projectSearchMessage = result.error
            return
        }
        runProjectSearch()
        projectSearchMessage = qsTr("Replaced %1 occurrences in %2 files")
            .arg(result.totalReplacements).arg(result.changedFiles)
        if (result.skippedDirty && result.skippedDirty.length > 0)
            projectSearchMessage += qsTr(" · skipped dirty: ") + result.skippedDirty.join(", ")
    }

    // Editing behavior ported from the original Noxide editor: pair opening
    // braces/parens/brackets/quotes, skip an existing closer, and expand
    // `{}` into an indented block on Enter.
    function editorSelection() {
        return {
            start: Math.min(editor.selectionStart, editor.selectionEnd),
            end: Math.max(editor.selectionStart, editor.selectionEnd)
        }
    }

    function editorInsertPair(opening, closing) {
        const range = editorSelection()
        if (range.start !== range.end) {
            const selected = editor.text.slice(range.start, range.end)
            editor.remove(range.start, range.end)
            editor.insert(range.start, opening + selected + closing)
            editor.deselect()
            editor.cursorPosition = range.start + opening.length + selected.length
        } else {
            const position = editor.cursorPosition
            editor.insert(position, opening + closing)
            editor.deselect()
            editor.cursorPosition = position + opening.length
        }
    }

    function editorSkipClosing(typed) {
        const range = editorSelection()
        if (range.start !== range.end)
            return false
        const value = editor.text
        const position = editor.cursorPosition
        if (position < value.length && value.charAt(position) === typed) {
            editor.cursorPosition = position + 1
            return true
        }
        // On a whitespace-only line, use a closer that already starts the
        // next line instead of inserting a duplicate.
        const lineStart = position === 0 ? 0 : value.lastIndexOf("\n", position - 1) + 1
        let lineEnd = value.indexOf("\n", position)
        if (lineEnd < 0)
            lineEnd = value.length
        if (value.slice(lineStart, lineEnd).trim() !== "" || lineEnd >= value.length)
            return false
        const nextStart = lineEnd + 1
        let nextEnd = value.indexOf("\n", nextStart)
        if (nextEnd < 0)
            nextEnd = value.length
        const nextLine = value.slice(nextStart, nextEnd)
        const nextTrimmed = nextLine.replace(/^\s+/, "")
        if (!nextTrimmed.startsWith(typed))
            return false
        editor.cursorPosition = nextStart + nextLine.length - nextTrimmed.length
        return true
    }

    function editorNewline() {
        const range = editorSelection()
        if (range.start !== range.end) {
            editor.remove(range.start, range.end)
            editor.cursorPosition = range.start
        }
        const value = editor.text
        const position = editor.cursorPosition
        const lineStart = position === 0 ? 0 : value.lastIndexOf("\n", position - 1) + 1
        let lineEnd = value.indexOf("\n", position)
        if (lineEnd < 0)
            lineEnd = value.length
        const line = value.slice(lineStart, lineEnd)
        const column = position - lineStart
        const left = line.slice(0, column)
        const right = line.slice(column)
        const indentMatch = line.match(/^ */)
        const indent = indentMatch ? indentMatch[0].length : 0
        const leftTrimmed = left.replace(/\s+$/, "")
        const rightTrimmed = right.replace(/^\s+/, "")
        const opensBlock = leftTrimmed.endsWith("{")
        const opensParen = leftTrimmed.endsWith("(")
        const opensBracket = leftTrimmed.endsWith("[")
        const closesBlock = rightTrimmed.startsWith("}")
        const closesParen = rightTrimmed.startsWith(")")
        const closesBracket = rightTrimmed.startsWith("]")
        const inner = " ".repeat(indent + 4)
        let replacement = ""
        let cursorOffset = 0
        if (opensBlock || opensParen || opensBracket) {
            let closesAfter = false
            if (opensBlock)
                closesAfter = closesBlock
            else if (opensParen)
                closesAfter = closesParen
            else
                closesAfter = closesBracket
            if (closesAfter)
                replacement = left + "\n" + inner + "\n" + " ".repeat(indent) + rightTrimmed
            else
                replacement = left + "\n" + inner + rightTrimmed
            cursorOffset = left.length + 1 + inner.length
        } else {
            replacement = left + "\n" + " ".repeat(indent) + rightTrimmed
            cursorOffset = left.length + 1 + indent
        }
        editor.remove(lineStart, lineEnd)
        editor.insert(lineStart, replacement)
        editor.deselect()
        editor.cursorPosition = lineStart + cursorOffset
    }

    function editorBackspace() {
        const range = editorSelection()
        if (range.start !== range.end)
            return false
        const position = editor.cursorPosition
        if (position < 4)
            return false
        const value = editor.text
        const lineStart = value.lastIndexOf("\n", position - 1) + 1
        const before = value.slice(lineStart, position)
        if (before.trim() !== "" || !before.endsWith("    "))
            return false
        editor.remove(position - 4, position)
        editor.cursorPosition = position - 4
        return true
    }

    function selectNextOccurrence() {
        const range = editorSelection()
        let needle = editor.selectedText
        if (!needle || needle.length === 0) {
            // select word under cursor
            const text = editor.text || ""
            let start = editor.cursorPosition
            let end = start
            while (start > 0 && /[A-Za-z0-9_]/.test(text.charAt(start - 1))) start--
            while (end < text.length && /[A-Za-z0-9_]/.test(text.charAt(end))) end++
            if (end <= start) return false
            editor.select(start, end)
            win.saveCursorState()
            return true
        }
        const text = editor.text || ""
        const from = Math.max(range.start, range.end)
        let idx = text.indexOf(needle, from)
        if (idx < 0) idx = text.indexOf(needle, 0)
        if (idx < 0) return false
        editor.select(idx, idx + needle.length)
        win.saveCursorState()
        return true
    }

    function currentLineBounds() {
        const text = editor.text || ""
        const pos = editor.cursorPosition
        let start = text.lastIndexOf("\n", Math.max(0, pos - 1))
        start = start < 0 ? 0 : start + 1
        let end = text.indexOf("\n", pos)
        if (end < 0) end = text.length
        return {start: start, end: end, text: text}
    }
    function deleteCurrentLine() {
        const b = currentLineBounds()
        const text = b.text
        let start = b.start
        let end = b.end
        if (end < text.length) end += 1
        else if (start > 0) start -= 1
        const newText = text.slice(0, start) + text.slice(end)
        editor.replace(0, text.length, newText)
        editor.cursorPosition = Math.min(start, newText.length)
    }
    function duplicateCurrentLine() {
        const b = currentLineBounds()
        const line = b.text.slice(b.start, b.end)
        const insert = "\n" + line
        editor.insert(b.end, insert)
        editor.cursorPosition = b.end + 1 + line.length
    }
    function moveCurrentLine(delta) {
        const b = currentLineBounds()
        const text = b.text
        const line = text.slice(b.start, b.end)
        let start = b.start
        let end = b.end
        let before = text.slice(0, start)
        let after = text.slice(end)
        if (delta < 0) {
            if (start === 0) return
            const prevStart = before.lastIndexOf("\n", start - 2)
            const pStart = prevStart < 0 ? 0 : prevStart + 1
            const prevLine = text.slice(pStart, start - 1)
            const newText = text.slice(0, pStart) + line + "\n" + prevLine + after
            editor.replace(0, text.length, newText)
            editor.cursorPosition = pStart + (editor.cursorPosition - start)
        } else {
            if (end >= text.length) return
            let nextEnd = after.indexOf("\n", 1)
            let nextLine = ""
            if (nextEnd < 0) { nextLine = after.slice(1); nextEnd = after.length }
            else { nextLine = after.slice(1, nextEnd) }
            const newText = before + nextLine + "\n" + line + after.slice(nextEnd < after.length ? nextEnd : after.length)
            editor.replace(0, text.length, newText)
            const nextStart = start + nextLine.length + 1
            editor.cursorPosition = nextStart + (editor.cursorPosition - start)
        }
    }

    function handleEditorKey(event) {
        // Undo/redo live in the document model rather than in TextArea's
        // QTextDocument, so handle them before TextArea eats the key itself.
        if ((event.modifiers & Qt.ControlModifier) !== 0 && (event.modifiers & (Qt.AltModifier | Qt.MetaModifier)) === 0) {
            if (event.key === Qt.Key_Z) {
                if ((event.modifiers & Qt.ShiftModifier) !== 0)
                    backend.redo()
                else
                    backend.undo()
                return true
            }
            if (event.key === Qt.Key_Y) {
                backend.redo()
                return true
            }
            if (event.key === Qt.Key_Slash) {
                backend.toggleLineComment()
                return true
            }
            if ((event.modifiers & Qt.ShiftModifier) !== 0 && event.key === Qt.Key_D) {
                duplicateCurrentLine()
                return true
            }
            if ((event.modifiers & Qt.ShiftModifier) !== 0 && event.key === Qt.Key_K) {
                deleteCurrentLine()
                return true
            }
            if (event.key === Qt.Key_D) {
                selectNextOccurrence()
                return true
            }
        }
        if ((event.modifiers & Qt.AltModifier) !== 0 && (event.modifiers & Qt.ControlModifier) === 0) {
            if (event.key === Qt.Key_Up) { moveCurrentLine(-1); return true }
            if (event.key === Qt.Key_Down) { moveCurrentLine(1); return true }
            if (event.key === Qt.Key_Z) {
                backend.command("toggleWordWrap")
                return true
            }
        }
        if (event.key === Qt.Key_F12) {
            backend.requestLspDefinition()
            return true
        }
        if ((event.modifiers & Qt.ControlModifier) !== 0 && (event.modifiers & Qt.ShiftModifier) !== 0 && event.key === Qt.Key_I) {
            backend.formatDocument()
            return true
        }
        if ((event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) !== 0)
            return false
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            editorNewline()
            return true
        }
        if (event.key === Qt.Key_Backspace)
            return editorBackspace()
        let typed = event.text
        if (!typed || typed.length !== 1) {
            if (event.key === Qt.Key_BraceLeft) typed = "{"
            else if (event.key === Qt.Key_BraceRight) typed = "}"
            else if (event.key === Qt.Key_ParenLeft) typed = "("
            else if (event.key === Qt.Key_ParenRight) typed = ")"
            else if (event.key === Qt.Key_BracketLeft) typed = "["
            else if (event.key === Qt.Key_BracketRight) typed = "]"
            else if (event.key === Qt.Key_QuoteDbl) typed = "\""
            else return false
        }
        if (typed === "{") {
            editorInsertPair("{", "}")
            return true
        }
        if (typed === "(") {
            editorInsertPair("(", ")")
            return true
        }
        if (typed === "[") {
            editorInsertPair("[", "]")
            return true
        }
        if (typed === "\"") {
            const range = editorSelection()
            if (range.start === range.end && editor.cursorPosition < editor.text.length &&
                editor.text.charAt(editor.cursorPosition) === "\"") {
                editor.cursorPosition += 1
            } else {
                editorInsertPair("\"", "\"")
            }
            return true
        }
        if (typed === "}" || typed === ")" || typed === "]")
            return editorSkipClosing(typed)
        return false
    }

    function ensureEditorCursorVisible() {
        if (editorScroll.width <= 0 || editorScroll.height <= 0)
            return
        const margin = 12
        const rect = editor.cursorRectangle
        let targetY = editorScroll.contentY
        if (rect.y < targetY + margin)
            targetY = rect.y - margin
        else if (rect.y + rect.height > targetY + editorScroll.height - margin)
            targetY = rect.y + rect.height - editorScroll.height + margin
        const maxY = Math.max(0, editorScroll.contentHeight - editorScroll.height)
        targetY = Math.max(0, Math.min(maxY, targetY))
        if (Math.abs(targetY - editorScroll.contentY) > 0.5)
            editorScroll.contentY = targetY

        let targetX = editorScroll.contentX
        if (rect.x < targetX + margin)
            targetX = rect.x - margin
        else if (rect.x + rect.width > targetX + editorScroll.width - margin)
            targetX = rect.x + rect.width - editorScroll.width + margin
        const maxX = Math.max(0, editorScroll.contentWidth - editorScroll.width)
        targetX = Math.max(0, Math.min(maxX, targetX))
        if (Math.abs(targetX - editorScroll.contentX) > 0.5)
            editorScroll.contentX = targetX
    }

    Shortcut { sequences: [StandardKey.Save]; onActivated: backend.saveFile() }
    Shortcut { sequences: [StandardKey.Undo]; onActivated: backend.undo() }
    Shortcut { sequences: [StandardKey.Redo]; onActivated: backend.redo() }
    Shortcut { sequences: [StandardKey.New]; onActivated: backend.newFile() }
    Shortcut { sequence: "Ctrl+R"; onActivated: backend.runNoxium("run") }
    Shortcut { sequence: "Ctrl+Shift+B"; onActivated: backend.runNoxium("build") }
    Shortcut { sequence: "Ctrl+="; onActivated: editorFontSize = Math.min(30, editorFontSize + 1) }
    Shortcut { sequence: "Ctrl++"; onActivated: editorFontSize = Math.min(30, editorFontSize + 1) }
    Shortcut { sequence: "Ctrl+-"; onActivated: editorFontSize = Math.max(10, editorFontSize - 1) }
    Shortcut { sequence: "Ctrl+0"; onActivated: editorFontSize = 14 }
    Shortcut { sequence: "Ctrl+P"; onActivated: showPalette("") }
    Shortcut { sequence: "Ctrl+Shift+P"; onActivated: showPalette(">") }
    Shortcut { sequence: "Ctrl+G"; onActivated: showPalette(":") }
    Shortcut { sequence: "Ctrl+Shift+O"; onActivated: showPalette("@") }
    Shortcut { sequence: "Ctrl+B"; onActivated: sidebarOpen = !sidebarOpen }
    Shortcut { sequence: "Ctrl+F"; onActivated: openFind(false) }
    Shortcut { sequence: "Ctrl+H"; onActivated: openFind(true) }
    Shortcut { sequence: "Ctrl+Shift+F"; onActivated: openProjectSearch() }
    Shortcut { sequence: "Ctrl+\\"; onActivated: backend.toggleSplit() }
    Shortcut { sequence: "Ctrl+Shift+\\"; onActivated: backend.swapSplit() }
    Shortcut { sequence: "Escape"; enabled: paletteOpen; onActivated: closePalette() }
    Shortcut { sequence: "Escape"; enabled: findBarOpen && !paletteOpen && !replacePreviewOpen; onActivated: closeFind() }
    onClosing: function(close) {
        backend.saveSession()
        close.accepted = true
    }

    header: Rectangle {
        height: 42
        color: Qt.darker(theme.background, 112)
        border.color: theme.colors.selection
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 16
            Label {
                text: "NOXIDE"
                color: theme.accent
                font.bold: true
                font.pixelSize: 16
            }
            Label {
                text: qsTr("Noxium IDE")
                color: theme.foreground
                opacity: 0.7
            }
            Item { Layout.fillWidth: true }
            Label {
                text: backend.dirty ? qsTr("Unsaved changes") : qsTr("Ready")
                color: backend.dirty ? theme.colors.orange : theme.colors.green
            }
            ToolButton { text: "⌘"; ToolTip.visible: hovered; ToolTip.text: qsTr("Command Center (Ctrl+P)"); onClicked: showPalette() }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.topMargin: 42
        spacing: 0

        Rectangle {
            Layout.preferredWidth: 54
            Layout.fillHeight: true
            color: Qt.darker(theme.background, 112)
            Column {
                anchors.top: parent.top
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 8
                topPadding: 14
                ToolButton {
                    text: sidebarOpen ? "‹" : "›"
                    font.pixelSize: 24
                    ToolTip.visible: hovered
                    ToolTip.text: sidebarOpen ? qsTr("Hide explorer") : qsTr("Show explorer")
                    onClicked: sidebarOpen = !sidebarOpen
                }
                ToolButton {
                    text: "▣"
                    font.pixelSize: 22
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Explorer")
                    onClicked: { sidebarOpen = true; sidebarMode = "explorer" }
                }
                ToolButton {
                    text: "⌕"
                    font.pixelSize: 22
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Search (Ctrl+Shift+F)")
                    onClicked: openProjectSearch()
                }
                ToolButton { text: "⑂"; font.pixelSize: 22; ToolTip.visible: hovered; ToolTip.text: qsTr("Source control") }
                ToolButton { text: "▶"; font.pixelSize: 22; ToolTip.visible: hovered; ToolTip.text: qsTr("Run") ; onClicked: backend.runNoxium("run") }
            }
        }

        Rectangle {
            Layout.preferredWidth: sidebarOpen ? 270 : 0
            Layout.fillHeight: true
            visible: sidebarOpen
            clip: true
            color: Qt.darker(theme.background, 112)
            ColumnLayout {
                visible: win.sidebarMode === "explorer"
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("EXPLORER"); color: theme.foreground; font.bold: true; font.pixelSize: 12 }
                    Item { Layout.fillWidth: true }
                    ToolButton {
                        text: "+"
                        font.pixelSize: 16
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("New file")
                        onClicked: openExplorerPrompt("newFile", qsTr("New file path"), explorerPrefillDirectory(), "")
                    }
                    ToolButton {
                        text: "▱"
                        font.pixelSize: 13
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("New folder")
                        onClicked: openExplorerPrompt("newFolder", qsTr("New folder path"), explorerPrefillDirectory(), "")
                    }
                    ToolButton {
                        text: "⟳"
                        font.pixelSize: 13
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Refresh explorer")
                        onClicked: backend.explorer.refresh()
                    }
                }
                Label {
                    text: backend.projectRoot === "" ? qsTr("NO PROJECT") : backend.projectRoot.split("/").pop().toUpperCase()
                    color: theme.accent
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                    font.pixelSize: 12
                }
                TextField {
                    id: explorerFilter
                    Layout.fillWidth: true
                    placeholderText: qsTr("Filter files…")
                    font.pixelSize: 12
                    text: backend.explorer.filter
                    onTextEdited: backend.explorer.filter = text
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    ToolButton {
                        text: qsTr("Rename")
                        font.pixelSize: 11
                        enabled: explorerSelectedPath !== ""
                        onClicked: {
                            const entry = backend.explorer.entries.find(function(item) { return item.path === explorerSelectedPath })
                            if (entry)
                                openExplorerPrompt("rename", qsTr("Rename or move (relative path)"), entry.relativePath, entry.path)
                        }
                    }
                    ToolButton {
                        text: qsTr("Delete")
                        font.pixelSize: 11
                        enabled: explorerSelectedPath !== ""
                        onClicked: deleteConfirmOpen = true
                    }
                    Item { Layout.fillWidth: true }
                }
                ListView {
                    id: files
                    objectName: "explorerFiles"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: backend.explorer.entries
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    delegate: Rectangle {
                        id: explorerRow
                        required property var modelData
                        width: files.width
                        height: 24
                        color: win.explorerSelectedPath === modelData.path
                               ? theme.colors.selection
                               : (explorerRowMouse.containsMouse ? Qt.lighter(theme.background, 135) : "transparent")
                        Label {
                            anchors.left: parent.left
                            anchors.leftMargin: 4 + modelData.depth * 13
                            anchors.right: parent.right
                            anchors.rightMargin: 4
                            anchors.verticalCenter: parent.verticalCenter
                            text: (modelData.isDir ? (modelData.expanded ? "▾ " : "▸ ") : "  ") + modelData.name
                            color: modelData.path === backend.currentFile || modelData.path === backend.splitFile
                                   ? theme.accent : (modelData.isDir ? theme.foreground : theme.foreground)
                            font.family: "monospace"
                            font.pixelSize: 12
                            font.bold: modelData.path === backend.currentFile
                            elide: Text.ElideMiddle
                        }
                        ToolTip.visible: explorerRowMouse.containsMouse
                        ToolTip.text: modelData.relativePath
                        MouseArea {
                            id: explorerRowMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: {
                                win.explorerSelectedPath = modelData.path
                                if (modelData.isDir)
                                    backend.explorer.toggleDirectory(modelData.path)
                                else
                                    backend.openFile(modelData.path)
                            }
                        }
                    }
                }
                Label {
                    visible: backend.explorer.entries.length === 0
                    text: qsTr("No files match.")
                    color: theme.foreground
                    opacity: 0.5
                    font.pixelSize: 11
                }

                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.colors.border || "#333" }

                Label {
                    text: qsTr("OUTLINE")
                    color: theme.foreground
                    font.bold: true
                    font.pixelSize: 12
                }
                ListView {
                    id: outlineList
                    objectName: "outlineList"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(180, Math.max(60, contentHeight))
                    clip: true
                    model: win.outlineSymbols
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    delegate: Rectangle {
                        required property var modelData
                        width: outlineList.width
                        height: 22
                        color: outlineMouse.containsMouse ? theme.colors.selection : "transparent"
                        Label {
                            anchors.left: parent.left
                            anchors.leftMargin: 4 + (modelData.parent === "" ? 0 : 12)
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            text: (modelData.kind === "struct" ? "◇ " : modelData.kind === "field" ? "· " : "ƒ ") + modelData.name
                            color: theme.foreground
                            font.family: "monospace"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                        MouseArea {
                            id: outlineMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: backend.gotoLine(modelData.line, modelData.column)
                        }
                    }
                }
                Label {
                    visible: win.outlineSymbols.length === 0
                    text: qsTr("No symbols")
                    color: theme.foreground
                    opacity: 0.5
                    font.pixelSize: 11
                }
            }
            ColumnLayout {
                visible: win.sidebarMode === "search"
                anchors.fill: parent
                anchors.margins: 10
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("SEARCH"); color: theme.foreground; font.bold: true; font.pixelSize: 12 }
                    Item { Layout.fillWidth: true }
                    ToolButton {
                        text: "▣"
                        font.pixelSize: 12
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Back to explorer")
                        onClicked: win.sidebarMode = "explorer"
                    }
                }
                TextField {
                    id: projectSearchField
                    objectName: "projectSearchField"
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search in project…")
                    font.pixelSize: 12
                    onAccepted: runProjectSearch()
                    Keys.onReturnPressed: function(event) {
                        if ((event.modifiers & Qt.ShiftModifier) !== 0) {
                            findNext(-1)
                        } else {
                            runProjectSearch()
                        }
                    }
                }
                TextField {
                    id: projectReplaceField
                    objectName: "projectReplaceField"
                    Layout.fillWidth: true
                    placeholderText: qsTr("Replace…")
                    font.pixelSize: 12
                }
                TextField {
                    id: projectSearchGlob
                    Layout.fillWidth: true
                    placeholderText: qsTr("files to include (e.g. *.nox, src/**)")
                    font.pixelSize: 11
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    ToolButton {
                        text: "Aa"
                        font.pixelSize: 11
                        checkable: true
                        checked: win.findCaseSensitive
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Match case")
                        onClicked: { win.findCaseSensitive = checked; if (projectSearchField.text !== "") runProjectSearch() }
                    }
                    ToolButton {
                        text: "ab"
                        font.pixelSize: 11
                        checkable: true
                        checked: win.findWholeWord
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Match whole word")
                        onClicked: { win.findWholeWord = checked; if (projectSearchField.text !== "") runProjectSearch() }
                    }
                    ToolButton {
                        text: ".*"
                        font.pixelSize: 11
                        checkable: true
                        checked: win.findRegex
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Use regular expression")
                        onClicked: { win.findRegex = checked; if (projectSearchField.text !== "") runProjectSearch() }
                    }
                    Item { Layout.fillWidth: true }
                    ToolButton {
                        text: qsTr("Search")
                        font.pixelSize: 11
                        onClicked: runProjectSearch()
                    }
                    ToolButton {
                        objectName: "projectPreviewReplaceButton"
                        text: qsTr("Replace…")
                        font.pixelSize: 11
                        enabled: projectSearchField.text !== ""
                        onClicked: requestProjectReplacePreview()
                    }
                }
                Label {
                    Layout.fillWidth: true
                    visible: projectSearchMessage !== ""
                    text: projectSearchMessage
                    color: theme.accent
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                }
                ListView {
                    id: projectSearchList
                    objectName: "projectSearchList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: win.projectSearchResults.matches || []
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    delegate: Rectangle {
                        id: projectResultRow
                        required property var modelData
                        width: projectSearchList.width
                        height: 38
                        color: projectResultRowMouse.containsMouse ? Qt.lighter(theme.background, 135) : "transparent"
                        Label {
                            anchors.left: parent.left
                            anchors.leftMargin: 4
                            anchors.right: parent.right
                            anchors.rightMargin: 4
                            anchors.top: parent.top
                            anchors.topMargin: 2
                            text: modelData.relativePath + ":" + modelData.line
                            color: theme.accent
                            font.pixelSize: 11
                            elide: Text.ElideMiddle
                        }
                        Label {
                            anchors.left: parent.left
                            anchors.leftMargin: 10
                            anchors.right: parent.right
                            anchors.rightMargin: 4
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 2
                            text: modelData.lineText
                            color: theme.foreground
                            font.family: "monospace"
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                        ToolTip.visible: projectResultRowMouse.containsMouse
                        ToolTip.text: modelData.relativePath + ":" + modelData.line + ":" + modelData.column
                        MouseArea {
                            id: projectResultRowMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: backend.gotoLocation(modelData.path, modelData.line, modelData.column)
                        }
                    }
                }
                Label {
                    visible: (win.projectSearchResults.count || 0) === 0 && projectSearchMessage === ""
                    Layout.fillWidth: true
                    text: qsTr("Search across the project (Ctrl+Shift+F).")
                    color: theme.foreground
                    opacity: 0.5
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 38
                color: theme.background
                ScrollView {
                    anchors.fill: parent
                    Row {
                        objectName: "tabStrip"
                        height: parent.height
                        Repeater {
                            model: backend.documents
                            delegate: Rectangle {
                                id: tab
                                objectName: "documentTab"
                                required property var modelData
                                required property int index
                                property bool didDrag: false
                                property int tabIndex: index
                                readonly property bool active: backend.currentDocumentId === modelData.id
                                readonly property bool splitActive: backend.splitDocumentId === modelData.id
                                width: Math.min(260, Math.max(150, tabText.implicitWidth + 52))
                                height: 38
                                color: active ? theme.background : Qt.darker(theme.background, 112)
                                border.width: active || splitActive ? 1 : 0
                                border.color: active ? theme.accent : theme.colors.selection
                                opacity: win.draggingTab && win.dragTabId === modelData.id ? 0.35 : 1.0
                                Label {
                                    id: tabText
                                    anchors.left: parent.left
                                    anchors.leftMargin: 14
                                    anchors.right: tabClose.left
                                    anchors.rightMargin: 4
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: (tab.splitActive ? "◫ " : "") + modelData.title + (modelData.dirty ? " ●" : "")
                                    elide: Text.ElideMiddle
                                    color: tab.active ? theme.accent : theme.foreground
                                }
                                ToolTip.visible: tabMouse.containsMouse
                                ToolTip.text: modelData.path === "" ? modelData.title : modelData.path
                                ToolButton {
                                    id: tabClose
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "×"
                                    onClicked: backend.closeDocument(modelData.id)
                                }
                                MouseArea {
                                    id: tabMouse
                                    anchors.fill: parent
                                    z: -1
                                    hoverEnabled: true
                                    property real pressX: 0
                                    onPressed: function(mouse) {
                                        pressX = mouse.x
                                        tab.didDrag = false
                                    }
                                    onPositionChanged: function(mouse) {
                                        if (!pressed)
                                            return
                                        if (!win.draggingTab && Math.abs(mouse.x - pressX) > 8) {
                                            win.draggingTab = true
                                            win.dragTabId = modelData.id
                                            win.dragTabIndex = tab.tabIndex
                                            win.dragTabTitle = modelData.title + (modelData.dirty ? " ●" : "")
                                            tab.didDrag = true
                                        }
                                        if (win.draggingTab && win.dragTabId === modelData.id) {
                                            const p = mapToItem(win.contentItem, mouse.x, mouse.y)
                                            win.dragGhostX = p.x - 70
                                            win.dragGhostY = p.y - 16
                                        }
                                    }
                                    onReleased: function(mouse) {
                                        if (win.draggingTab && win.dragTabId === modelData.id) {
                                            const strip = tabStrip.mapFromItem(tab, mouse.x, mouse.y)
                                            win.finishTabDrag(strip.x)
                                        }
                                    }
                                    onClicked: {
                                        if (!tab.didDrag)
                                            backend.activateDocument(modelData.id)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                objectName: "findBar"
                visible: win.findBarOpen
                Layout.fillWidth: true
                Layout.preferredHeight: win.findReplaceOpen ? 82 : 44
                color: Qt.darker(theme.background, 118)
                border.color: theme.colors.selection
                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    anchors.topMargin: 5
                    anchors.bottomMargin: 5
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        TextField {
                            id: findField
                            objectName: "findField"
                            Layout.preferredWidth: 240
                            Layout.maximumWidth: 360
                            Layout.fillWidth: true
                            placeholderText: qsTr("Find…")
                            font.family: "monospace"
                            font.pixelSize: 12
                            onTextChanged: if (win.findBarOpen) win.updateFind(true)
                            Keys.onReturnPressed: function(event) {
                                win.findNext((event.modifiers & Qt.ShiftModifier) !== 0 ? -1 : 1)
                            }
                            Keys.onEnterPressed: function(event) {
                                win.findNext((event.modifiers & Qt.ShiftModifier) !== 0 ? -1 : 1)
                            }
                            Keys.onEscapePressed: win.closeFind()
                        }
                        ToolButton {
                            text: "Aa"
                            font.pixelSize: 11
                            checkable: true
                            checked: win.findCaseSensitive
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Match case")
                            onClicked: { win.findCaseSensitive = checked; win.updateFind(true) }
                        }
                        ToolButton {
                            text: "ab"
                            font.pixelSize: 11
                            checkable: true
                            checked: win.findWholeWord
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Match whole word")
                            onClicked: { win.findWholeWord = checked; win.updateFind(true) }
                        }
                        ToolButton {
                            text: ".*"
                            font.pixelSize: 11
                            checkable: true
                            checked: win.findRegex
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Use regular expression")
                            onClicked: { win.findRegex = checked; win.updateFind(true) }
                        }
                        Label {
                            id: findStatusLabel
                            objectName: "findStatusLabel"
                            Layout.preferredWidth: 110
                            text: win.findStatus
                            color: theme.accent
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                        Item { Layout.fillWidth: true }
                        ToolButton {
                            text: "↑"
                            font.pixelSize: 12
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Previous match (Shift+Enter)")
                            onClicked: win.findNext(-1)
                        }
                        ToolButton {
                            text: "↓"
                            font.pixelSize: 12
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Next match (Enter)")
                            onClicked: win.findNext(1)
                        }
                        ToolButton {
                            text: "⇄"
                            font.pixelSize: 12
                            checkable: true
                            checked: win.findReplaceOpen
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Toggle replace")
                            onClicked: win.findReplaceOpen = checked
                        }
                        ToolButton {
                            text: "✕"
                            font.pixelSize: 12
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Close find")
                            onClicked: win.closeFind()
                        }
                    }
                    RowLayout {
                        visible: win.findReplaceOpen
                        Layout.fillWidth: true
                        spacing: 4
                        TextField {
                            id: replaceField
                            objectName: "replaceField"
                            Layout.preferredWidth: 240
                            Layout.maximumWidth: 360
                            Layout.fillWidth: true
                            placeholderText: qsTr("Replace…")
                            font.family: "monospace"
                            font.pixelSize: 12
                            Keys.onReturnPressed: win.replaceCurrentMatch()
                            Keys.onEscapePressed: win.closeFind()
                        }
                        ToolButton {
                            text: qsTr("Replace")
                            font.pixelSize: 11
                            onClicked: win.replaceCurrentMatch()
                        }
                        ToolButton {
                            objectName: "replaceAllButton"
                            text: qsTr("Replace All")
                            font.pixelSize: 11
                            onClicked: win.replaceAllInFileAction()
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: "Noxium  UTF-8  LF  Spaces:4  Ln " + (editor.text.substring(0, editor.cursorPosition).split("\n").length) + ", Col " + ((editor.cursorPosition - editor.text.lastIndexOf("\n", Math.max(0, editor.cursorPosition-1)) ))
                            color: theme.colors.comment || theme.foreground
                            font.pixelSize: 11
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.background
                clip: true
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 4

                    Label {
                        id: breadcrumbs
                        objectName: "breadcrumbs"
                        Layout.fillWidth: true
                        text: win.breadcrumb
                        color: theme.foreground
                        opacity: 0.75
                        font.family: "monospace"
                        font.pixelSize: 11
                        elide: Text.ElideMiddle
                    }

                GridLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    columns: backend.splitEnabled && backend.splitOrientation !== "vertical" ? 2 : 1
                    columnSpacing: 6
                    rowSpacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumWidth: 0
                        Layout.minimumHeight: 0
                        Layout.preferredWidth: 100
                        Layout.preferredHeight: 100
                        spacing: 0

                    Item {
                        Layout.preferredWidth: 48
                        Layout.fillHeight: true
                        Layout.topMargin: 6
                        Layout.bottomMargin: 6
                        clip: true
                        Label {
                            id: lineNumbers
                            objectName: "lineNumbers"
                            width: parent.width
                            y: -editorScroll.contentY
                            text: {
                                var count = editor.text.split("\n").length
                                var bad = ({})
                                const probs = backend.problems
                                for (let p = 0; p < probs.length; ++p) {
                                    const pr = probs[p]
                                    if (pr.file === backend.currentFile) bad[(pr.line || 0) + 1] = true
                                }
                                var result = ""
                                for (let i = 1; i <= count; ++i) result += (bad[i] ? "●" : " ") + i + "\n"
                                return result
                            }
                            color: theme.colors.comment || theme.colors.muted
                            horizontalAlignment: Text.AlignRight
                            rightPadding: 12
                            topPadding: 12
                            font.family: "monospace"
                            font.pixelSize: editorFontSize
                        }
                    }

                    Rectangle {
                        id: editorFrame
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.margins: 6
                        radius: 7
                        color: "transparent"
                        border.width: editor.activeFocus ? 2 : 1
                        border.color: editor.activeFocus ? "#c084fc" : "#7c3aad"
                        clip: true

                        Flickable {
                            id: editorScroll
                            objectName: "editorScroll"
                            anchors.fill: parent
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            flickableDirection: Flickable.HorizontalAndVerticalFlick
                            contentWidth: editor.width
                            contentHeight: editor.height
                            onContentXChanged: if (!syncingEditor && backend.currentDocumentId >= 0) backend.setScrollState(contentX, contentY)
                            onContentYChanged: if (!syncingEditor && backend.currentDocumentId >= 0) backend.setScrollState(contentX, contentY)

                            ScrollBar.vertical: ScrollBar {
                                id: verticalScrollBar
                                policy: ScrollBar.AlwaysOn
                                visible: editorScroll.contentHeight > editorScroll.height + 0.5
                                contentItem: Rectangle {
                                    implicitWidth: 6
                                    radius: 3
                                    color: verticalScrollBar.pressed ? "#e9d5ff" : "#a855f7"
                                }
                                background: Rectangle {
                                    implicitWidth: 8
                                    color: "transparent"
                                }
                            }
                            ScrollBar.horizontal: ScrollBar {
                                id: horizontalScrollBar
                                policy: ScrollBar.AlwaysOn
                                visible: editorScroll.contentWidth > editorScroll.width + 0.5
                                contentItem: Rectangle {
                                    implicitHeight: 6
                                    radius: 3
                                    color: horizontalScrollBar.pressed ? "#e9d5ff" : "#a855f7"
                                }
                                background: Rectangle {
                                    implicitHeight: 8
                                    color: "transparent"
                                }
                            }

                            TextArea {
                                id: editor
                                objectName: "editor"
                                width: Math.max(editorScroll.width, contentWidth + leftPadding + rightPadding)
                                height: Math.max(editorScroll.height, contentHeight + topPadding + bottomPadding)
                                wrapMode: backend.wordWrap ? TextEdit.WrapAnywhere : TextEdit.NoWrap
                                topPadding: 12
                                leftPadding: 12
                                rightPadding: 12
                                bottomPadding: 12
                                selectByMouse: true
                                persistentSelection: true
                                font.family: "monospace"
                                font.pixelSize: editorFontSize
                                color: theme.foreground
                                selectionColor: theme.colors.selection
                                selectedTextColor: theme.foreground
                                background: Rectangle { color: "transparent" }
                                Keys.onPressed: function(event) {
                                    if (win.handleEditorKey(event))
                                        event.accepted = true
                                }
                                onCursorRectangleChanged: win.ensureEditorCursorVisible()
                                Component.onCompleted: {
                                    syncingEditor = true
                                    text = backend.editorText
                                    syncingEditor = false
                                    backend.attachSyntaxHighlighter(textDocument)
                                    win.syncEditorFromBackend()
                                }
                                onTextChanged: if (!syncingEditor) backend.setEditorText(text)
                                onCursorPositionChanged: win.saveCursorState()
                                onSelectionStartChanged: win.saveCursorState()
                                onSelectionEndChanged: win.saveCursorState()
                            }
                        }
                    }

                    }

                    ColumnLayout {
                        visible: backend.splitEnabled
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumWidth: 0
                        Layout.minimumHeight: 0
                        Layout.preferredWidth: 100
                        Layout.preferredHeight: 100
                        spacing: 0

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 30
                            color: Qt.darker(theme.background, 118)
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 4
                                spacing: 4
                                Label {
                                    text: "◫ " + backend.splitTitle + (backend.splitDirty ? " ●" : "")
                                    color: theme.accent
                                    font.pixelSize: 12
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                                ToolButton {
                                    text: "⇄"
                                    font.pixelSize: 13
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Swap panes (Ctrl+Shift+\\)")
                                    onClicked: backend.swapSplit()
                                }
                                ToolButton {
                                    text: backend.splitOrientation === "vertical" ? "◫" : "▤"
                                    font.pixelSize: 13
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Toggle split orientation")
                                    onClicked: backend.setSplitOrientation(backend.splitOrientation === "vertical" ? "horizontal" : "vertical")
                                }
                                ToolButton {
                                    text: "×"
                                    font.pixelSize: 13
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Close split")
                                    onClicked: backend.closeSplit()
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 0

                            Item {
                                Layout.preferredWidth: 48
                                Layout.fillHeight: true
                                clip: true
                                Label {
                                    id: splitLineNumbers
                                    objectName: "splitLineNumbers"
                                    width: parent.width
                                    y: -splitScroll.contentY
                                    text: {
                                        var count = splitEditor.text.split("\n").length
                                        var result = ""
                                        for (let i = 1; i <= count; ++i) result += i + "\n"
                                        return result
                                    }
                                    color: theme.colors.comment || theme.colors.muted
                                    horizontalAlignment: Text.AlignRight
                                    rightPadding: 12
                                    topPadding: 12
                                    font.family: "monospace"
                                    font.pixelSize: editorFontSize
                                }
                            }

                            Rectangle {
                                id: splitFrame
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.margins: 6
                                radius: 7
                                color: "transparent"
                                border.width: splitEditor.activeFocus ? 2 : 1
                                border.color: splitEditor.activeFocus ? theme.accent : theme.colors.selection
                                clip: true

                                Flickable {
                                    id: splitScroll
                                    objectName: "splitScroll"
                                    anchors.fill: parent
                                    clip: true
                                    boundsBehavior: Flickable.StopAtBounds
                                    contentWidth: splitEditor.width
                                    contentHeight: splitEditor.height
                                    onContentXChanged: if (!win.syncingSplit && backend.splitEnabled) backend.setSplitScrollState(contentX, contentY)
                                    onContentYChanged: if (!win.syncingSplit && backend.splitEnabled) backend.setSplitScrollState(contentX, contentY)

                                    ScrollBar.vertical: ScrollBar {
                                        id: splitVerticalScrollBar
                                        policy: ScrollBar.AlwaysOn
                                        visible: splitScroll.contentHeight > splitScroll.height + 0.5
                                        contentItem: Rectangle {
                                            implicitWidth: 6
                                            radius: 3
                                            color: splitVerticalScrollBar.pressed ? "#e9d5ff" : "#a855f7"
                                        }
                                        background: Rectangle {
                                            implicitWidth: 8
                                            color: "transparent"
                                        }
                                    }
                                    ScrollBar.horizontal: ScrollBar {
                                        id: splitHorizontalScrollBar
                                        policy: ScrollBar.AlwaysOn
                                        visible: splitScroll.contentWidth > splitScroll.width + 0.5
                                        contentItem: Rectangle {
                                            implicitHeight: 6
                                            radius: 3
                                            color: splitHorizontalScrollBar.pressed ? "#e9d5ff" : "#a855f7"
                                        }
                                        background: Rectangle {
                                            implicitHeight: 8
                                            color: "transparent"
                                        }
                                    }

                                    TextArea {
                                        id: splitEditor
                                        objectName: "splitEditor"
                                        width: Math.max(splitScroll.width, contentWidth + leftPadding + rightPadding)
                                        height: Math.max(splitScroll.height, contentHeight + topPadding + bottomPadding)
                                        wrapMode: backend.wordWrap ? TextEdit.WrapAnywhere : TextEdit.NoWrap
                                        topPadding: 12
                                        leftPadding: 12
                                        rightPadding: 12
                                        bottomPadding: 12
                                        selectByMouse: true
                                        persistentSelection: true
                                        font.family: "monospace"
                                        font.pixelSize: editorFontSize
                                        color: theme.foreground
                                        selectionColor: theme.colors.selection
                                        selectedTextColor: theme.foreground
                                        background: Rectangle { color: "transparent" }
                                        Keys.onPressed: function(event) {
                                            if ((event.modifiers & Qt.ControlModifier) !== 0 && (event.modifiers & (Qt.AltModifier | Qt.MetaModifier)) === 0) {
                                                if (event.key === Qt.Key_Z) {
                                                    if ((event.modifiers & Qt.ShiftModifier) !== 0)
                                                        backend.redoSplit()
                                                    else
                                                        backend.undoSplit()
                                                    event.accepted = true
                                                } else if (event.key === Qt.Key_Y) {
                                                    backend.redoSplit()
                                                    event.accepted = true
                                                }
                                            }
                                        }
                                        Component.onCompleted: {
                                            backend.attachSyntaxHighlighter(textDocument)
                                            win.syncSplitEditorFromBackend()
                                        }
                                        onTextChanged: if (!win.syncingSplit) backend.setSplitText(text)
                                        onCursorPositionChanged: win.saveSplitCursorState()
                                        onSelectionStartChanged: win.saveSplitCursorState()
                                        onSelectionEndChanged: win.saveSplitCursorState()
                                    }
                                }
                            }
                        }
                    }
                }

                Connections {
                    target: backend
                    function onCurrentDocumentChanged() {
                        win.syncEditorFromBackend()
                        win.refreshOutline()
                    }
                    function onEditorTextChanged() {
                        if (editor.text !== backend.editorText)
                            win.syncEditorFromBackend()
                        win.refreshOutline()
                    }
                    function onCursorStateChanged() {
                        if (!syncingEditor)
                            win.applyCursorFromBackend()
                        win.refreshBreadcrumb()
                    }
                    function onSplitChanged() {
                        win.syncSplitEditorFromBackend()
                    }
                    function onSplitStateChanged() {
                        if (backend.splitEnabled && splitEditor.text !== backend.splitText)
                            win.syncSplitEditorFromBackend()
                    }
                    function onSplitCursorStateChanged() {
                        if (backend.splitEnabled && !win.syncingSplit)
                            win.applySplitCursorFromBackend()
                    }
                }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 170
                color: Qt.darker(theme.background, 112)
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            text: qsTr("OUTPUT")
                            color: win.bottomPanel === "output" ? theme.accent : theme.foreground
                            font.bold: true
                            MouseArea { anchors.fill: parent; onClicked: win.bottomPanel = "output" }
                        }
                        Label {
                            objectName: "problemsTab"
                            text: qsTr("PROBLEMS (%1)").arg(backend.problems.length)
                            color: win.bottomPanel === "problems" ? theme.accent : theme.foreground
                            font.bold: true
                            MouseArea { anchors.fill: parent; onClicked: win.bottomPanel = "problems" }
                        }
                        Label {
                            objectName: "terminalTab"
                            text: qsTr("TERMINAL")
                            color: win.bottomPanel === "terminal" ? theme.accent : theme.foreground
                            font.bold: true
                            MouseArea { anchors.fill: parent; onClicked: win.bottomPanel = "terminal" }
                        }
                        Item { Layout.fillWidth: true }
                    }
                    ScrollView {
                        visible: win.bottomPanel === "output"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        TextArea {
                            readOnly: true
                            text: backend.output
                            color: theme.foreground
                            font.family: "monospace"
                            wrapMode: TextEdit.Wrap
                            background: Rectangle { color: "transparent" }
                        }
                    }
                    ListView {
                        id: problemsList
                        objectName: "problemsList"
                        visible: win.bottomPanel === "problems"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        model: backend.problems
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                        delegate: Rectangle {
                            required property var modelData
                            width: problemsList.width
                            height: 22
                            color: problemMouse.containsMouse ? theme.colors.selection : "transparent"
                            Label {
                                anchors.fill: parent
                                anchors.leftMargin: 4
                                verticalAlignment: Text.AlignVCenter
                                text: (modelData.file || "") + ":" + ((modelData.line || 0) + 1) + ":" + ((modelData.column || 0) + 1) + "  " + (modelData.message || "")
                                color: theme.foreground
                                font.family: "monospace"
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                            MouseArea {
                                id: problemMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                onClicked: backend.gotoLocation(modelData.file || "", (modelData.line || 0) + 1, (modelData.column || 0) + 1)
                            }
                        }
                    }
                    ColumnLayout {
                        visible: win.bottomPanel === "terminal"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            TextField {
                                id: terminalInput
                                objectName: "terminalInput"
                                Layout.fillWidth: true
                                placeholderText: qsTr("Command (runs in shell)")
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: theme.foreground
                                Keys.onReturnPressed: {
                                    if (text.length > 0) {
                                        backend.terminal.start("/bin/bash", ["-lc", text], backend.projectRoot)
                                        text = ""
                                    }
                                }
                            }
                            ToolButton {
                                text: qsTr("Run")
                                font.pixelSize: 11
                                onClicked: {
                                    if (terminalInput.text.length > 0) {
                                        backend.terminal.start("/bin/bash", ["-lc", terminalInput.text], backend.projectRoot)
                                        terminalInput.text = ""
                                    }
                                }
                            }
                            ToolButton {
                                text: qsTr("Stop")
                                font.pixelSize: 11
                                onClicked: backend.terminal.stop()
                            }
                            ToolButton {
                                text: qsTr("Clear")
                                font.pixelSize: 11
                                onClicked: backend.terminal.clear()
                            }
                        }
                        ScrollView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            TextArea {
                                objectName: "terminalOutput"
                                readOnly: true
                                text: backend.terminal.output
                                color: theme.foreground
                                font.family: "monospace"
                                font.pixelSize: 11
                                wrapMode: TextEdit.Wrap
                                background: Rectangle { color: "transparent" }
                            }
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: tabDragGhost
        visible: win.draggingTab
        z: 1000
        x: win.dragGhostX
        y: win.dragGhostY
        width: 200
        height: 32
        radius: 4
        color: Qt.darker(theme.background, 125)
        border.color: theme.accent
        opacity: 0.9
        Label {
            anchors.fill: parent
            anchors.leftMargin: 12
            verticalAlignment: Text.AlignVCenter
            text: win.dragTabTitle
            color: theme.accent
            elide: Text.ElideMiddle
        }
    }

    Popup {
        id: explorerPrompt
        objectName: "explorerPrompt"
        visible: explorerPromptOpen
        anchors.centerIn: Overlay.overlay
        width: Math.min(460, win.width - 80)
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        padding: 14
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        onClosed: explorerPromptOpen = false
        ColumnLayout {
            anchors.fill: parent
            spacing: 10
            Label { text: explorerPromptTitle; color: theme.accent; font.bold: true }
            TextField {
                id: explorerPromptField
                Layout.fillWidth: true
                placeholderText: qsTr("path relative to project root")
                font.family: "monospace"
                Keys.onReturnPressed: submitExplorerPrompt()
                Keys.onEnterPressed: submitExplorerPrompt()
                Keys.onEscapePressed: explorerPromptOpen = false
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Cancel"); onClicked: explorerPromptOpen = false }
                Button { text: qsTr("OK"); highlighted: true; onClicked: submitExplorerPrompt() }
            }
        }
    }

    Popup {
        id: deleteConfirm
        visible: deleteConfirmOpen
        anchors.centerIn: Overlay.overlay
        width: Math.min(420, win.width - 80)
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        padding: 16
        background: Rectangle { color: theme.background; border.color: theme.colors.red; radius: theme.radius }
        onClosed: deleteConfirmOpen = false
        ColumnLayout {
            anchors.fill: parent
            spacing: 12
            Label { text: qsTr("Delete this file or folder?"); color: theme.foreground; font.bold: true }
            Label {
                text: explorerSelectedPath.split("/").pop()
                color: theme.foreground
                opacity: 0.7
                font.family: "monospace"
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Cancel"); onClicked: deleteConfirmOpen = false }
                Button { text: qsTr("Delete"); onClicked: deleteSelectedExplorerEntry() }
            }
        }
    }

    Popup {
        id: replacePreview
        objectName: "replacePreview"
        visible: replacePreviewOpen
        anchors.centerIn: Overlay.overlay
        width: Math.min(780, win.width - 80)
        height: Math.min(560, win.height - 120)
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        padding: 14
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        onClosed: replacePreviewOpen = false
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: qsTr("Replace all preview — %1 replacements in %2 files")
                        .arg(replacePreviewResult.totalReplacements || 0)
                        .arg(replacePreviewResult.fileCount || 0)
                    color: theme.accent
                    font.bold: true
                }
                Item { Layout.fillWidth: true }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: Qt.darker(theme.background, 115)
                radius: 4
                clip: true
                ListView {
                    id: previewList
                    anchors.fill: parent
                    anchors.margins: 4
                    clip: true
                    model: win.replacePreviewRows
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    delegate: Item {
                        id: previewRow
                        required property var modelData
                        width: previewList.width
                        height: modelData.showFile ? 42 : 20
                        Label {
                            visible: previewRow.modelData.showFile
                            x: 4
                            y: 1
                            width: parent.width - 8
                            height: 16
                            text: previewRow.modelData.relativePath
                            color: theme.accent
                            font.pixelSize: 11
                            font.bold: true
                            elide: Text.ElideMiddle
                        }
                        Label {
                            x: 6
                            y: previewRow.modelData.showFile ? 19 : 1
                            width: parent.width - 12
                            height: 18
                            text: (previewRow.modelData.kind === "add" ? "+ "
                                   : previewRow.modelData.kind === "remove" ? "- " : "  ")
                                  + previewRow.modelData.text
                            color: previewRow.modelData.kind === "add" ? theme.colors.green
                                   : previewRow.modelData.kind === "remove" ? theme.colors.red
                                   : theme.foreground
                            opacity: previewRow.modelData.kind === "context" ? 0.6 : 1.0
                            font.family: "monospace"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Cancel"); onClicked: replacePreviewOpen = false }
                Button {
                    objectName: "replacePreviewApply"
                    text: qsTr("Replace All")
                    highlighted: true
                    onClicked: applyProjectReplacement()
                }
            }
        }
    }

    Popup {
        id: palette
        visible: paletteOpen
        anchors.centerIn: Overlay.overlay
        width: Math.min(620, win.width - 80)
        height: Math.min(430, win.height - 100)
        modal: true
        focus: true
        padding: 0
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        ColumnLayout {
            anchors.fill: parent
            spacing: 0
            TextField {
                id: paletteField
                objectName: "paletteField"
                Layout.fillWidth: true
                placeholderText: win.palettePlaceholder()
                font.pixelSize: 16
                onTextChanged: refreshPalette()
                Keys.onReturnPressed: acceptPalette(paletteList.currentIndex)
                Keys.onEnterPressed: acceptPalette(paletteList.currentIndex)
                Keys.onUpPressed: if (paletteList.currentIndex > 0) paletteList.currentIndex -= 1
                Keys.onDownPressed: if (paletteList.currentIndex < paletteResults.length - 1) paletteList.currentIndex += 1
                Keys.onEscapePressed: closePalette()
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.colors.selection }
            ListView {
                id: paletteList
                objectName: "paletteList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: win.paletteResults
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                delegate: Rectangle {
                    id: paletteRow
                    required property var modelData
                    required property int index
                    width: paletteList.width
                    height: 42
                    color: paletteList.currentIndex === index ? theme.colors.selection : "transparent"
                    Label {
                        anchors.left: parent.left
                        anchors.leftMargin: 14
                        anchors.right: paletteDescription.left
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.label
                        color: theme.foreground
                        elide: Text.ElideMiddle
                    }
                    Label {
                        id: paletteDescription
                        anchors.right: paletteShortcut.left
                        anchors.rightMargin: 12
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(220, implicitWidth)
                        text: modelData.description || ""
                        color: theme.accent
                        opacity: 0.85
                        font.pixelSize: 12
                        elide: Text.ElideLeft
                        horizontalAlignment: Text.AlignRight
                    }
                    Label {
                        id: paletteShortcut
                        anchors.right: parent.right
                        anchors.rightMargin: 14
                        anchors.verticalCenter: parent.verticalCenter
                        width: 86
                        text: modelData.shortcut || ""
                        color: theme.foreground
                        opacity: 0.6
                        font.pixelSize: 11
                        font.family: "monospace"
                        horizontalAlignment: Text.AlignRight
                    }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: {
                            paletteList.currentIndex = index
                            acceptPalette(index)
                        }
                    }
                }
            }
            Label {
                visible: win.paletteResults.length === 0
                Layout.alignment: Qt.AlignHCenter
                Layout.bottomMargin: 18
                text: qsTr("No matching results")
                color: theme.foreground
                opacity: 0.6
            }
        }
    }

    property string updateVersion: ""
    property string updateUrl: ""

    Dialog {
        id: updateDialog
        modal: true
        title: qsTr("Update available")
        anchors.centerIn: parent
        width: Math.min(520, win.width - 80)
        standardButtons: Dialog.No | Dialog.Yes
        onAccepted: {
            if (win.updateUrl.length > 0)
                Qt.openUrlExternally(win.updateUrl)
        }
        contentItem: ColumnLayout {
            spacing: 10
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.foreground
                text: qsTr("A new version of Noxide is available (%1).\n\nCurrent version: %2\n\nDo you want to download the update now?")
                    .arg(win.updateVersion)
                    .arg(Backend.appVersion)
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.accent
                text: win.updateUrl
            }
        }
        background: Rectangle {
            color: theme.background
            border.color: theme.accent
            radius: 10
        }
    }

    Connections {
        target: Backend
        function onUpdateAvailable(latestVersion, downloadUrl) {
            win.updateVersion = latestVersion
            win.updateUrl = downloadUrl
            updateDialog.open()
        }
    }

    Component.onCompleted: {
        Backend.checkForUpdates()
    }
}
