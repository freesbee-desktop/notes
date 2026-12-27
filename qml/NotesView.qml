pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Freesbee.UI
import Freesbee.Notes

Item {
    id: root

    required property NotesController controller

    signal closeWindowRequested()

    property bool previewMode: controller.startPreview
    property bool syncingEditor: false
    property string pendingDeleteId: ""

    readonly property color editorBg: Theme.dark ? "#121D2B" : "#FFFFFF"

    function syncEditorFromController() {
        syncingEditor = true
        editor.text = controller.currentContent
        syncingEditor = false
    }

    function insertChecklistItem() {
        if (!controller.hasSelection)
            return
        if (previewMode)
            previewMode = false
        const pos = editor.cursorPosition
        const text = editor.text
        const needsNewline = pos > 0 && text.charAt(pos - 1) !== "\n"
        const snippet = (needsNewline ? "\n- [ ] " : "- [ ] ")
        editor.insert(pos, snippet)
        editor.forceActiveFocus()
    }

    function requestDelete(noteId: string) {
        if (noteId === "")
            return
        pendingDeleteId = noteId
        deleteDialog.open()
    }

    Component.onCompleted: {
        syncEditorFromController()
        if (controller.startWithNew) {
            previewMode = false
            editor.cursorPosition = editor.text.length
            editor.forceActiveFocus()
        }
    }

    Binding {
        target: root.controller
        property: "previewVisible"
        value: root.previewMode
    }

    // Opened again (New Note in the app grid, freesbee-notes --new): the note
    // is made here, so two processes never hold their own copies.
    Connections {
        target: AppInstance
        function onOpened(request) {
            root.previewMode = false
            root.controller.handleRequest(request)
        }
    }

    Connections {
        target: root.controller
        function onSelectionChanged() {
            root.syncEditorFromController()
        }
        function onFocusEditorRequested() {
            root.previewMode = false
            editor.cursorPosition = editor.text.length
            editor.forceActiveFocus()
        }
    }

    readonly property var menus: [
        {
            label: qsTr("File"),
            items: [
                {
                    label: qsTr("New Note"),
                    shortcut: "Ctrl+N",
                    action: function () { root.controller.createNote() }
                },
                {
                    label: qsTr("Duplicate Note"),
                    enabled: root.controller.hasSelection,
                    action: function () { root.controller.duplicateNoteById(root.controller.selectedId) }
                },
                {
                    label: qsTr("Export Markdown…"),
                    shortcut: "Ctrl+E",
                    enabled: root.controller.hasSelection,
                    action: function () {
                        exportChooser.saveFile(
                            qsTr("Export Note"),
                            root.controller.exportDefaultFolder,
                            root.controller.currentFileName)
                    }
                },
                { separator: true },
                {
                    label: qsTr("Move Note to Trash"),
                    enabled: root.controller.hasSelection,
                    action: function () { root.requestDelete(root.controller.selectedId) }
                },
                { separator: true },
                {
                    label: qsTr("Quit"),
                    shortcut: "Ctrl+Q",
                    action: function () {
                        root.controller.flushSave()
                        root.closeWindowRequested()
                    }
                }
            ]
        },
        {
            label: qsTr("Edit"),
            items: [
                {
                    label: qsTr("Find Notes…"),
                    shortcut: "Ctrl+F",
                    action: function () { searchField.forceActiveFocus() }
                },
                {
                    label: qsTr("Insert Checklist Item"),
                    shortcut: "Ctrl+Shift+L",
                    enabled: root.controller.hasSelection,
                    action: function () { root.insertChecklistItem() }
                },
                {
                    label: root.controller.currentPinned ? qsTr("Unpin Note") : qsTr("Pin Note"),
                    shortcut: "Ctrl+Shift+P",
                    enabled: root.controller.hasSelection,
                    action: function () { root.controller.togglePinCurrent() }
                }
            ]
        },
        {
            label: qsTr("View"),
            items: [
                {
                    label: root.previewMode ? qsTr("Edit Mode") : qsTr("Preview Mode"),
                    shortcut: "Ctrl+P",
                    enabled: root.controller.hasSelection,
                    action: function () { root.previewMode = !root.previewMode }
                },
                { separator: true },
                {
                    label: Theme.dark ? qsTr("Light Mode") : qsTr("Dark Mode"),
                    action: function () { FreesbeeTheme.setDark(!Theme.dark) }
                }
            ]
        },
        {
            label: qsTr("Help"),
            items: [
                {
                    label: qsTr("About Notes"),
                    action: function () { aboutDialog.open() }
                }
            ]
        }
    ]

    Shortcut { sequence: "Ctrl+N"; onActivated: root.controller.createNote() }
    Shortcut { sequence: "Ctrl+F"; onActivated: searchField.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+P"; enabled: root.controller.hasSelection; onActivated: root.previewMode = !root.previewMode }
    Shortcut { sequence: "Ctrl+Shift+L"; enabled: root.controller.hasSelection; onActivated: root.insertChecklistItem() }
    Shortcut { sequence: "Ctrl+Shift+P"; enabled: root.controller.hasSelection; onActivated: root.controller.togglePinCurrent() }
    Shortcut {
        sequence: "Ctrl+E"
        enabled: root.controller.hasSelection
        onActivated: exportChooser.saveFile(
            qsTr("Export Note"),
            root.controller.exportDefaultFolder,
            root.controller.currentFileName)
    }
    Shortcut {
        sequence: "Ctrl+Q"
        onActivated: {
            root.controller.flushSave()
            root.closeWindowRequested()
        }
    }

    component NoteRowCard: Item {
        id: card

        required property var noteData
        readonly property bool selected: String(noteData.id) === root.controller.selectedId
        readonly property bool pinned: Boolean(noteData.pinned)

        Layout.fillWidth: true
        Layout.preferredHeight: 66

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusMd
            color: card.selected ? Theme.primarySubtle
                 : cardHover.hovered ? Theme.hover : "transparent"
            border.color: card.selected ? Theme.primary : "transparent"
            border.width: card.selected ? 1 : 0
        }

        Rectangle {
            visible: card.selected
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: 3
            height: 38
            radius: 2
            color: Theme.primary
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 10
            anchors.topMargin: 9
            anchors.bottomMargin: 9
            spacing: 4

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Text {
                    Layout.fillWidth: true
                    text: String(card.noteData.title)
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textSm
                    font.weight: card.selected ? Font.DemiBold : Font.Medium
                    color: Theme.textPrimary
                }

                Rectangle {
                    visible: card.pinned
                    Layout.preferredWidth: 6
                    Layout.preferredHeight: 6
                    radius: 3
                    color: Theme.primary
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    text: String(card.noteData.dateText)
                    textFormat: Text.PlainText
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                    font.weight: Font.Medium
                    color: card.selected ? Theme.primary : Theme.textDisabled
                }

                Text {
                    Layout.fillWidth: true
                    text: String(card.noteData.preview)
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                    color: Theme.textSecondary
                }
            }
        }

        HoverHandler {
            id: cardHover
            cursorShape: Qt.PointingHandCursor
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: Qt.PointingHandCursor
            onClicked: function (mouse) {
                const nid = String(card.noteData.id)
                root.controller.selectNote(nid)
                if (mouse.button === Qt.RightButton) {
                    const pos = card.mapToItem(root, mouse.x, mouse.y)
                    noteContextMenu.noteId = nid
                    noteContextMenu.notePinned = card.pinned
                    noteContextMenu.model = [
                        {
                            label: card.pinned ? qsTr("Unpin Note") : qsTr("Pin Note"),
                            icon: Icons.pushPin,
                            action: function () { root.controller.togglePinById(nid) }
                        },
                        {
                            label: qsTr("Duplicate"),
                            icon: Icons.copy,
                            action: function () { root.controller.duplicateNoteById(nid) }
                        },
                        null,
                        {
                            label: qsTr("Move to Trash"),
                            icon: Icons.trash,
                            danger: true,
                            action: function () { root.requestDelete(nid) }
                        }
                    ]
                    noteContextMenu.popup(pos.x, pos.y)
                }
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ── Left Sidebar ──────────────────────────────────────────────────────
        Rectangle {
            Layout.preferredWidth: 264
            Layout.fillHeight: true
            color: Theme.panel

            Rectangle {
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                width: 1
                color: Theme.border
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                // Search + New Note bar
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 12
                    Layout.rightMargin: 13
                    Layout.topMargin: 12
                    Layout.bottomMargin: 10
                    spacing: 8

                    SearchInput {
                        id: searchField
                        Layout.fillWidth: true
                        placeholder: qsTr("Search notes…")
                        text: root.controller.searchQuery
                        onTextChanged: root.controller.searchQuery = text
                        onCleared: root.controller.searchQuery = ""
                    }

                    Button {
                        iconName: Icons.plus
                        iconOnly: true
                        variant: Button.Variant.Filled
                        size: Button.Size.Sm
                        onClicked: root.controller.createNote()
                    }
                }

                // Scrollable Notes List
                Flickable {
                    id: sidebarFlick
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: width
                    contentHeight: listCol.implicitHeight + 16
                    boundsBehavior: Flickable.StopAtBounds

                    ColumnLayout {
                        id: listCol
                        x: 10
                        y: 4
                        width: sidebarFlick.width - 21
                        spacing: 6

                        // Pinned section
                        Text {
                            visible: root.controller.pinnedNotes.length > 0
                            Layout.leftMargin: 6
                            Layout.topMargin: 2
                            text: qsTr("PINNED")
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.Bold
                            color: Theme.textDisabled
                        }

                        Repeater {
                            model: root.controller.pinnedNotes
                            delegate: NoteRowCard {
                                required property var modelData
                                noteData: modelData
                            }
                        }

                        // Regular notes section
                        Text {
                            visible: root.controller.regularNotes.length > 0
                            Layout.leftMargin: 6
                            Layout.topMargin: root.controller.pinnedNotes.length > 0 ? 10 : 2
                            text: qsTr("NOTES")
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.Bold
                            color: Theme.textDisabled
                        }

                        Repeater {
                            model: root.controller.regularNotes
                            delegate: NoteRowCard {
                                required property var modelData
                                noteData: modelData
                            }
                        }

                        // Empty search result
                        Text {
                            visible: root.controller.visibleNoteCount === 0
                            Layout.fillWidth: true
                            Layout.topMargin: 28
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            text: root.controller.searchQuery !== ""
                                ? qsTr("No matching notes")
                                : qsTr("No notes yet")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                            color: Theme.textDisabled
                        }
                    }
                }

                // Sidebar footer
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30
                    color: Theme.panel

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        height: 1
                        color: Theme.border
                    }

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 14
                        anchors.verticalCenter: parent.verticalCenter
                        text: {
                            const n = root.controller.totalNoteCount
                            const countText = n === 1 ? qsTr("1 note") : qsTr("%1 notes").arg(n)
                            return root.controller.demoMode
                                ? qsTr("%1 · Demo").arg(countText)
                                : qsTr("%1 · Local Markdown").arg(countText)
                        }
                        textFormat: Text.PlainText
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                        color: Theme.textDisabled
                    }
                }
            }
        }

        // ── Right Editor / Preview Pane ───────────────────────────────────────
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: root.editorBg

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                // Editor top toolbar
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 46
                    color: Theme.panel

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 1
                        color: Theme.border
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 12
                        spacing: 8

                        Rectangle {
                            visible: root.controller.hasSelection
                            Layout.preferredWidth: 7
                            Layout.preferredHeight: 7
                            radius: 4
                            color: root.controller.hasUnsavedChanges ? Theme.warning : Theme.success
                        }

                        Text {
                            visible: root.controller.hasSelection
                            Layout.fillWidth: true
                            text: root.controller.savedStatusText
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textXs
                            color: Theme.textSecondary
                        }

                        Item {
                            visible: !root.controller.hasSelection
                            Layout.fillWidth: true
                        }

                        SegmentedControl {
                            visible: root.controller.hasSelection
                            model: [qsTr("Edit"), qsTr("Preview")]
                            currentIndex: root.previewMode ? 1 : 0
                            onSelectionChanged: function (idx) {
                                root.previewMode = (idx === 1)
                            }
                        }

                        Button {
                            visible: root.controller.hasSelection && !root.previewMode
                            iconName: Icons.checkSquare
                            iconOnly: true
                            variant: Button.Variant.Neutral
                            size: Button.Size.Sm
                            onClicked: root.insertChecklistItem()
                        }

                        Button {
                            visible: root.controller.hasSelection
                            text: qsTr("Pin")
                            iconName: Icons.pushPin
                            variant: root.controller.currentPinned ? Button.Variant.Tonal : Button.Variant.Neutral
                            size: Button.Size.Sm
                            onClicked: root.controller.togglePinCurrent()
                        }

                        Button {
                            visible: root.controller.hasSelection
                            iconName: Icons.trash
                            iconOnly: true
                            variant: Button.Variant.Neutral
                            size: Button.Size.Sm
                            onClicked: root.requestDelete(root.controller.selectedId)
                        }
                    }
                }

                // Error banner
                Rectangle {
                    visible: root.controller.errorMessage !== ""
                    Layout.fillWidth: true
                    Layout.preferredHeight: 36
                    color: Theme.errorSubtle

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 8
                        spacing: 8

                        Icon {
                            name: Icons.warningCircle
                            size: 16
                            color: Theme.error
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.controller.errorMessage
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textXs
                            color: Theme.textPrimary
                        }

                        Button {
                            iconName: Icons.x
                            iconOnly: true
                            variant: Button.Variant.Ghost
                            size: Button.Size.Sm
                            onClicked: root.controller.clearError()
                        }
                    }
                }

                // Empty state when all notes deleted
                Item {
                    visible: !root.controller.hasSelection
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 12

                        Image {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 56
                            Layout.preferredHeight: 56
                            source: "qrc:/qt/qml/Freesbee/Notes/assets/icons/freesbee-notes.svg"
                            sourceSize.width: 56
                            sourceSize.height: 56
                            smooth: true
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("No Note Selected")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textLg
                            font.weight: Font.DemiBold
                            color: Theme.textPrimary
                        }

                        Button {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("New Note")
                            iconName: Icons.plus
                            variant: Button.Variant.Filled
                            size: Button.Size.Sm
                            onClicked: root.controller.createNote()
                        }
                    }
                }

                // Edit Mode Surface
                Flickable {
                    id: editorFlick
                    visible: root.controller.hasSelection && !root.previewMode
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: width
                    contentHeight: Math.max(height, editor.implicitHeight + 64)
                    boundsBehavior: Flickable.StopAtBounds

                    TextEdit {
                        id: editor
                        x: 36
                        y: 26
                        width: Math.max(200, editorFlick.width - 72)
                        height: Math.max(editorFlick.height - 52, implicitHeight)
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        color: Theme.textPrimary
                        selectionColor: Theme.primarySubtle
                        selectedTextColor: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: 15
                        tabStopDistance: 28

                        onTextChanged: {
                            if (!root.syncingEditor)
                                root.controller.updateCurrentContent(text)
                        }

                        Text {
                            visible: editor.text === ""
                            text: qsTr("Start writing…\n\nTip: Use # for headings and - [ ] for checklists.")
                            font.family: Theme.fontFamily
                            font.pixelSize: 15
                            color: Theme.textDisabled
                        }
                    }
                }

                // Formatted Safe Markdown Preview Surface (interactive checklists, PlainText only)
                Flickable {
                    id: previewFlick
                    visible: root.controller.hasSelection && root.previewMode
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: width
                    contentHeight: previewCol.implicitHeight + 56
                    boundsBehavior: Flickable.StopAtBounds

                    ColumnLayout {
                        id: previewCol
                        x: 36
                        y: 26
                        width: Math.max(200, previewFlick.width - 72)
                        spacing: 10

                        Repeater {
                            model: root.controller.previewBlocks

                            delegate: Item {
                                id: blk
                                required property var modelData
                                readonly property string kind: String(modelData.kind)
                                readonly property string txt: String(modelData.text)
                                readonly property bool isChecked: Boolean(modelData.checked)
                                readonly property int lineIdx: Number(modelData.lineIndex)

                                Layout.fillWidth: true
                                Layout.preferredHeight: blkContent.implicitHeight

                                ColumnLayout {
                                    id: blkContent
                                    width: parent.width
                                    spacing: 0

                                    Text {
                                        visible: blk.kind === "heading"
                                        Layout.fillWidth: true
                                        Layout.bottomMargin: 4
                                        text: blk.txt
                                        textFormat: Text.PlainText
                                        wrapMode: Text.WordWrap
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 23
                                        font.weight: Font.Bold
                                        color: Theme.textPrimary
                                    }

                                    Text {
                                        visible: blk.kind === "subheading"
                                        Layout.fillWidth: true
                                        Layout.topMargin: 6
                                        text: blk.txt
                                        textFormat: Text.PlainText
                                        wrapMode: Text.WordWrap
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 17
                                        font.weight: Font.DemiBold
                                        color: Theme.textPrimary
                                    }

                                    Text {
                                        visible: blk.kind === "paragraph"
                                        Layout.fillWidth: true
                                        text: blk.txt
                                        textFormat: Text.PlainText
                                        wrapMode: Text.WordWrap
                                        lineHeight: 1.45
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 14
                                        color: Theme.textSecondary
                                    }

                                    // Interactive checklist row
                                    Item {
                                        visible: blk.kind === "checklist"
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: Math.max(24, checkRow.implicitHeight)

                                        RowLayout {
                                            id: checkRow
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            spacing: 10

                                            Rectangle {
                                                Layout.preferredWidth: 18
                                                Layout.preferredHeight: 18
                                                Layout.alignment: Qt.AlignTop
                                                Layout.topMargin: 2
                                                radius: 4
                                                color: blk.isChecked ? Theme.primary : "transparent"
                                                border.color: blk.isChecked ? Theme.primary : Theme.borderStrong
                                                border.width: 2

                                                Icon {
                                                    visible: blk.isChecked
                                                    anchors.centerIn: parent
                                                    name: Icons.check
                                                    size: 12
                                                    color: Theme.textOnPrimary
                                                }
                                            }

                                            Text {
                                                Layout.fillWidth: true
                                                text: blk.txt
                                                textFormat: Text.PlainText
                                                wrapMode: Text.WordWrap
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 14
                                                font.strikeout: blk.isChecked
                                                color: blk.isChecked ? Theme.textDisabled : Theme.textPrimary
                                            }
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: root.controller.toggleChecklistLine(blk.lineIdx)
                                        }
                                    }

                                    // Bullet list row
                                    RowLayout {
                                        visible: blk.kind === "bullet"
                                        Layout.fillWidth: true
                                        spacing: 10

                                        Rectangle {
                                            Layout.preferredWidth: 6
                                            Layout.preferredHeight: 6
                                            Layout.alignment: Qt.AlignTop
                                            Layout.topMargin: 7
                                            radius: 3
                                            color: Theme.primary
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: blk.txt
                                            textFormat: Text.PlainText
                                            wrapMode: Text.WordWrap
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 14
                                            color: Theme.textPrimary
                                        }
                                    }

                                    // Code block card
                                    Rectangle {
                                        visible: blk.kind === "code"
                                        Layout.fillWidth: true
                                        Layout.topMargin: 4
                                        Layout.bottomMargin: 4
                                        Layout.preferredHeight: codeTxt.implicitHeight + 24
                                        radius: Theme.radiusMd
                                        color: Theme.surface
                                        border.color: Theme.border
                                        border.width: 1

                                        Text {
                                            id: codeTxt
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            anchors.leftMargin: 14
                                            anchors.rightMargin: 14
                                            text: blk.txt
                                            textFormat: Text.PlainText
                                            wrapMode: Text.Wrap
                                            lineHeight: 1.4
                                            font.family: Theme.fontFamilyMono
                                            font.pixelSize: 12
                                            color: Theme.primary
                                        }
                                    }

                                    Divider {
                                        visible: blk.kind === "divider"
                                        Layout.fillWidth: true
                                        Layout.topMargin: 6
                                        Layout.bottomMargin: 6
                                    }
                                }
                            }
                        }
                    }
                }

                // Bottom Status Bar
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30
                    color: Theme.panel

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        height: 1
                        color: Theme.border
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        spacing: 12

                        Text {
                            Layout.fillWidth: true
                            text: root.controller.currentFileName
                            textFormat: Text.PlainText
                            elide: Text.ElideMiddle
                            font.family: Theme.fontFamilyMono
                            font.pixelSize: 11
                            color: Theme.textDisabled
                        }

                        Text {
                            text: root.controller.statsText
                            textFormat: Text.PlainText
                            font.family: Theme.fontFamily
                            font.pixelSize: 11
                            color: Theme.textDisabled
                        }
                    }
                }
            }
        }
    }

    ContextMenu {
        id: noteContextMenu
        property string noteId: ""
        property bool notePinned: false
        anchor: root
        openOnRightClick: false
        onTriggered: function (index, item) {
            if (item && item.action)
                item.action()
        }
    }

    FileChooser {
        id: exportChooser
        onAccepted: function (path) {
            root.controller.exportCurrent(path)
        }
    }

    Dialog {
        id: deleteDialog
        title: qsTr("Move Note to Trash?")
        preferredWidth: 360

        ColumnLayout {
            width: parent.width
            spacing: 10

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("You can put it back from the Trash in Files.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
                color: Theme.textSecondary
            }
        }

        footer: Row {
            spacing: Theme.sp2

            Button {
                text: qsTr("Cancel")
                variant: Button.Variant.Ghost
                size: Button.Size.Sm
                onClicked: deleteDialog.close()
            }

            Button {
                text: qsTr("Move to Trash")
                variant: Button.Variant.Danger
                size: Button.Size.Sm
                onClicked: {
                    root.controller.deleteNoteById(root.pendingDeleteId)
                    root.pendingDeleteId = ""
                    deleteDialog.close()
                }
            }
        }
    }

    AboutDialog {
        id: aboutDialog
        appVersion: root.controller.appVersion
        onOpenUrlRequested: function (url) { root.controller.openExternalUrl(url) }
    }
}
