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
    property bool paletteOpen: false
    property bool sidebarOpen: true
    property int editorFontSize: 14
    property var paletteItems: [
        { key: "run", label: qsTr("Run current file") },
        { key: "check", label: qsTr("Check current file") },
        { key: "test", label: qsTr("Run test dashboard") },
        { key: "build", label: qsTr("Build native binary") },
        { key: "manifest", label: qsTr("Validate manifest") },
        { key: "save", label: qsTr("Save file") },
        { key: "new", label: qsTr("New file") }
    ]

    function showPalette() {
        paletteOpen = true
        paletteField.text = ""
        paletteField.forceActiveFocus()
    }

    function closePalette() {
        paletteOpen = false
        editor.forceActiveFocus()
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
    Shortcut { sequence: "Ctrl+P"; onActivated: showPalette() }
    Shortcut { sequence: "Ctrl+Shift+P"; onActivated: showPalette() }
    Shortcut { sequence: "Ctrl+B"; onActivated: sidebarOpen = !sidebarOpen }
    Shortcut { sequence: "Escape"; enabled: paletteOpen; onActivated: closePalette() }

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
                ToolButton { text: "▣"; font.pixelSize: 22; ToolTip.visible: hovered; ToolTip.text: qsTr("Explorer") }
                ToolButton { text: "⌕"; font.pixelSize: 22; ToolTip.visible: hovered; ToolTip.text: qsTr("Search"); onClicked: showPalette() }
                ToolButton { text: "⑂"; font.pixelSize: 22; ToolTip.visible: hovered; ToolTip.text: qsTr("Source control") }
                ToolButton { text: "▶"; font.pixelSize: 22; ToolTip.visible: hovered; ToolTip.text: qsTr("Run") ; onClicked: backend.runNoxium("run") }
            }
        }

        Rectangle {
            Layout.preferredWidth: sidebarOpen ? 250 : 0
            Layout.fillHeight: true
            visible: sidebarOpen
            clip: true
            color: Qt.darker(theme.background, 112)
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10
                Label { text: qsTr("EXPLORER"); color: theme.foreground; font.bold: true; font.pixelSize: 12 }
                Label {
                    text: backend.projectRoot === "" ? qsTr("NO PROJECT") : backend.projectRoot.split("/").pop().toUpperCase()
                    color: theme.accent
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                }
                ToolButton {
                    text: qsTr("+ New Noxium file")
                    Layout.fillWidth: true
                    onClicked: backend.newFile()
                }
                ListView {
                    id: files
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: backend.projectFiles
                    delegate: ItemDelegate {
                        width: files.width
                        text: "  " + modelData.split("/").pop()
                        highlighted: backend.currentFile === modelData
                        onClicked: backend.openFile(modelData)
                        ToolTip.visible: hovered
                        ToolTip.text: modelData
                    }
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
                                readonly property bool active: backend.currentDocumentId === modelData.id
                                width: Math.min(260, Math.max(150, tabText.implicitWidth + 52))
                                height: 38
                                color: active ? theme.background : Qt.darker(theme.background, 112)
                                Label {
                                    id: tabText
                                    anchors.left: parent.left
                                    anchors.leftMargin: 14
                                    anchors.right: tabClose.left
                                    anchors.rightMargin: 4
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.title + (modelData.dirty ? " ●" : "")
                                    elide: Text.ElideMiddle
                                    color: tab.active ? theme.accent : theme.foreground
                                }
                                ToolButton {
                                    id: tabClose
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "×"
                                    onClicked: backend.closeDocument(modelData.id)
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    z: -1
                                    onClicked: backend.activateDocument(modelData.id)
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.background
                RowLayout {
                    anchors.fill: parent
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
                                wrapMode: TextEdit.NoWrap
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

                    Connections {
                        target: backend
                        function onCurrentDocumentChanged() {
                            win.syncEditorFromBackend()
                        }
                        function onEditorTextChanged() {
                            if (editor.text !== backend.editorText)
                                win.syncEditorFromBackend()
                        }
                        function onCursorStateChanged() {
                            if (!syncingEditor)
                                win.applyCursorFromBackend()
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
                    Label { text: qsTr("OUTPUT"); color: theme.accent; font.bold: true }
                    ScrollView {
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
                Layout.fillWidth: true
                placeholderText: qsTr("Search commands…")
                font.pixelSize: 16
                onTextChanged: paletteList.currentIndex = 0
                Keys.onEscapePressed: closePalette()
            }
            ListView {
                id: paletteList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: win.paletteItems.filter(function(item) {
                    return paletteField.text === "" || item.label.toLowerCase().indexOf(paletteField.text.toLowerCase()) >= 0
                })
                delegate: ItemDelegate {
                    width: paletteList.width
                    text: modelData.label
                    highlighted: ListView.isCurrentItem
                    onClicked: {
                        backend.command(modelData.key)
                        closePalette()
                    }
                }
                Keys.onReturnPressed: {
                    if (currentItem) {
                        backend.command(paletteList.model[paletteList.currentIndex].key)
                        closePalette()
                    }
                }
            }
        }
    }
}
