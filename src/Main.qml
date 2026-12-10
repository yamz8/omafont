import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omafont

ApplicationWindow {
    id: win
    width: 1120
    height: 740
    minimumWidth: 900
    minimumHeight: 620
    visible: true
    title: backend.dirty ? qsTr("%1 (unsaved)").arg(backend.name) : backend.name
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool typing: sampleField.activeFocus || nameField.activeFocus
    readonly property bool dialogUp: confirmDialog.opened || metricsDialog.opened
    readonly property bool blocked: typing || dialogUp || help.opened
    // Secondary text. A theme's own muted color is for borders and comments,
    // and on many palettes it is too close to the background to read at 12 px.
    readonly property color dim: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.62)
    property string pending: ""
    // Set once the user has answered the question about unsaved changes, so
    // the close that follows is not asked again.
    property bool leaving: false

    // Closing the window from the compositor is the same question as Q.
    onClosing: function (close) {
        if (leaving || !backend.dirty)
            return
        close.accepted = false
        ask("quit")
    }

    function ask(action) {
        if (!backend.dirty) {
            run(action)
            return
        }
        pending = action
        confirmDialog.open()
    }
    function run(action) {
        pending = ""
        if (action === "quit") {
            leaving = true
            Qt.quit()
        }
        else if (action === "new")
            backend.newFont()
        else if (action === "open")
            backend.pickOpen()
    }

    Shortcut { sequence: "Space"; enabled: !win.blocked; onActivated: backend.primaryAction() }
    Shortcut { sequence: "Left"; enabled: !win.blocked; onActivated: backend.moveCursor(-1, 0, false) }
    Shortcut { sequence: "Right"; enabled: !win.blocked; onActivated: backend.moveCursor(1, 0, false) }
    Shortcut { sequence: "Up"; enabled: !win.blocked; onActivated: backend.moveCursor(0, -1, false) }
    Shortcut { sequence: "Down"; enabled: !win.blocked; onActivated: backend.moveCursor(0, 1, false) }
    Shortcut { sequence: "Shift+Left"; enabled: !win.blocked; onActivated: backend.moveCursor(-1, 0, true) }
    Shortcut { sequence: "Shift+Right"; enabled: !win.blocked; onActivated: backend.moveCursor(1, 0, true) }
    Shortcut { sequence: "Shift+Up"; enabled: !win.blocked; onActivated: backend.moveCursor(0, -1, true) }
    Shortcut { sequence: "Shift+Down"; enabled: !win.blocked; onActivated: backend.moveCursor(0, 1, true) }
    Shortcut { sequence: "Tab"; enabled: !win.blocked; onActivated: backend.toggleTool() }
    Shortcut { sequence: "Delete"; enabled: !win.blocked; onActivated: backend.eraseAtCursor() }
    Shortcut { sequence: "Ctrl+Backspace"; enabled: !win.blocked; onActivated: backend.clearGlyph() }
    Shortcut { sequence: "Ctrl+I"; enabled: !win.blocked; onActivated: backend.invertGlyph() }
    Shortcut { sequence: "Ctrl+H"; enabled: !win.blocked; onActivated: backend.flipHorizontal() }
    Shortcut { sequence: "Ctrl+Shift+H"; enabled: !win.blocked; onActivated: backend.flipVertical() }
    Shortcut { sequence: "Alt+Left"; enabled: !win.blocked; onActivated: backend.shiftGlyph(-1, 0) }
    Shortcut { sequence: "Alt+Right"; enabled: !win.blocked; onActivated: backend.shiftGlyph(1, 0) }
    Shortcut { sequence: "Alt+Up"; enabled: !win.blocked; onActivated: backend.shiftGlyph(0, -1) }
    Shortcut { sequence: "Alt+Down"; enabled: !win.blocked; onActivated: backend.shiftGlyph(0, 1) }
    Shortcut { sequence: "PgUp"; enabled: !win.blocked; onActivated: backend.selectDelta(-1) }
    Shortcut { sequence: "PgDown"; enabled: !win.blocked; onActivated: backend.selectDelta(1) }
    Shortcut { sequence: "Ctrl+N"; onActivated: win.ask("new") }
    Shortcut { sequence: "Ctrl+O"; onActivated: win.ask("open") }
    Shortcut { sequence: "Ctrl+S"; onActivated: backend.save() }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: backend.saveAs() }
    Shortcut { sequence: "Ctrl+E"; onActivated: backend.exportFont() }
    Shortcut { sequence: "Ctrl+Shift+E"; onActivated: backend.installFont() }
    Shortcut { sequence: "Ctrl+M"; onActivated: metricsDialog.open() }
    Shortcut { sequences: [StandardKey.Undo]; enabled: !win.blocked; onActivated: backend.undo() }
    Shortcut { sequences: [StandardKey.Redo]; enabled: !win.blocked; onActivated: backend.redo() }
    Shortcut { sequence: "?"; enabled: !win.typing && !win.dialogUp; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: !win.blocked; onActivated: win.ask("quit") }

    Connections {
        target: backend
        function onSaveFinished(ok) {
            if (!ok) {
                win.pending = ""
                return
            }
            if (win.pending !== "")
                win.run(win.pending)
        }
    }

    Item {
        id: root
        anchors.fill: parent
        focus: true
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        Keys.onPressed: function (event) {
            if (win.blocked || event.key === Qt.Key_Q || event.key === Qt.Key_Space)
                return
            if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
                return
            if (event.text.length !== 1)
                return
            const code = event.text.codePointAt(0)
            if (code > 32 && code <= 126 && event.text !== "?") {
                backend.selectCode(code)
                event.accepted = true
            }
        }

        // Anchors, not a fillHeight row: the specimen's implicit height is the
        // whole pangram, and a layout treats that as a minimum and squeezes the
        // editor down to nothing.
        Rectangle {
            id: mapPane
            width: 268
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: previewPane.top
            color: theme.background

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Label {
                            text: qsTr("Glyphs")
                            color: win.dim
                            font.pixelSize: 13
                        }

                        GridView {
                            id: map
                            objectName: "map"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            // Four columns, with a strip left for the scrollbar so
                            // it does not sit on the last glyph.
                            readonly property int stride: 4
                            cellWidth: Math.floor((width - 12) / stride)
                            cellHeight: 64
                            clip: true
                            model: backend.characters
                            currentIndex: backend.code - 32
                            // Don't chase the selection on every resize, but do
                            // bring it into view once the list has a height, or
                            // the editor shows A while the list shows space.
                            highlightFollowsCurrentItem: false
                            keyNavigationEnabled: false
                            boundsBehavior: Flickable.StopAtBounds

                            function showCurrent() {
                                if (height < 1 || count < 1)
                                    return
                                positionViewAtIndex(Math.max(0, currentIndex), GridView.Contain)
                            }
                            onHeightChanged: showCurrent()

                            Connections {
                                target: backend
                                function onSelectionChanged() {
                                    map.showCurrent()
                                }
                            }

                            ScrollBar.vertical: ScrollBar {
                                policy: map.contentHeight > map.height + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                                width: 6
                                padding: 1
                                background: Rectangle { color: "transparent" }
                                contentItem: Rectangle {
                                    implicitWidth: 4
                                    radius: Math.min(2, theme.radius)
                                    color: win.dim
                                    opacity: 0.85
                                }
                            }

                            delegate: Item {
                                id: cell
                                required property var modelData
                                required property int index
                                width: GridView.view.cellWidth
                                height: GridView.view.cellHeight

                                readonly property int dot: Math.max(1, Math.floor(40 / Math.max(backend.columns, backend.rows)))

                                Rectangle {
                                    anchors.fill: parent
                                    anchors.margins: 2
                                    radius: Math.min(4, theme.radius)
                                    clip: true
                                    color: modelData.code === backend.code
                                           ? (theme.colors.selection || theme.foreground)
                                           : (cellHover.containsMouse ? (theme.colors.lighter_background || "transparent") : "transparent")
                                    border.width: modelData.code === backend.code ? 2 : 0
                                    border.color: theme.accent

                                    GlyphView {
                                        id: glyph
                                        visible: !empty
                                        anchors.centerIn: parent
                                        source: backend
                                        code: modelData.code
                                        dot: cell.dot
                                        ink: theme.foreground
                                    }
                                    Label {
                                        anchors.fill: parent
                                        anchors.margins: 4
                                        visible: glyph.empty
                                        text: modelData.code === 32 ? qsTr("sp") : modelData.label
                                        color: win.dim
                                        font.pixelSize: 16
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        elide: Text.ElideRight
                                    }
                                }
                                MouseArea {
                                    id: cellHover
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    onClicked: {
                                        // Out of the sample field, or the keys keep typing there.
                                        root.forceActiveFocus()
                                        backend.selectCode(modelData.code)
                                    }
                                    preventStealing: true
                                }
                            }
                        }
                    }
                }

        Rectangle {
            width: 1
            anchors.left: mapPane.right
            anchors.top: mapPane.top
            anchors.bottom: mapPane.bottom
            color: theme.colors.selection || theme.foreground
        }

        Item {
            anchors.left: mapPane.right
            anchors.leftMargin: 1
            anchors.right: parent.right
            anchors.top: mapPane.top
            anchors.bottom: mapPane.bottom

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 20
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            Label {
                                text: backend.code === 32 ? qsTr("space") : backend.character
                                font.pixelSize: 36
                                Layout.alignment: Qt.AlignVCenter
                            }
                            ColumnLayout {
                                spacing: 0
                                // A bounded width, or the Q note stays one long line
                                // and runs into the font name. Hidden when it isn't Q,
                                // so the column collapses back to the code.
                                Layout.fillWidth: backend.code === 81
                                Layout.maximumWidth: 300
                                Label {
                                    text: backend.codeLabel
                                    color: win.dim
                                }
                                Label {
                                    text: backend.toolLabel
                                    color: theme.accent
                                }
                                Label {
                                    visible: backend.code === 81
                                    text: qsTr("Q quits, so choose this glyph from the list.")
                                    color: win.dim
                                    font.pixelSize: 12
                                    wrapMode: Text.Wrap
                                    Layout.fillWidth: true
                                }
                            }
                            Item { Layout.fillWidth: true }
                            ColumnLayout {
                                spacing: 0
                                Layout.alignment: Qt.AlignVCenter
                                Label {
                                    text: backend.name
                                    font.pixelSize: 18
                                    font.underline: namePress.containsMouse
                                    Layout.alignment: Qt.AlignRight
                                    Layout.maximumWidth: 240
                                    elide: Text.ElideRight
                                    MouseArea {
                                        id: namePress
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: metricsDialog.open()
                                    }
                                }
                                Label {
                                    Layout.alignment: Qt.AlignRight
                                    color: win.dim
                                    text: {
                                        const unused = translator.language
                                        return qsTr("%1 × %2")
                                            .arg(Number(backend.columns).toLocaleString(Qt.locale(), "f", 0))
                                            .arg(Number(backend.rows).toLocaleString(Qt.locale(), "f", 0))
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: metricsDialog.open()
                                    }
                                }
                            }
                        }

                        Item {
                            id: canvas
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            readonly property int gap: 3
                            readonly property int cell: {
                                const byW = Math.floor((width - (backend.columns - 1) * gap) / Math.max(1, backend.columns))
                                const byH = Math.floor((height - (backend.rows - 1) * gap) / Math.max(1, backend.rows))
                                return Math.max(6, Math.min(byW, byH, 56))
                            }
                            // Read once here, not once per cell: each read copies the glyph.
                            readonly property var bits: backend.glyphRows
                            readonly property int gridWidth: backend.columns * cell + Math.max(0, backend.columns - 1) * gap
                            readonly property int gridHeight: backend.rows * cell + Math.max(0, backend.rows - 1) * gap

                            // The glyphs before and after, ghosted at the grid's own
                            // scale: a letter is judged beside its neighbours, and a
                            // click steps to one. Left out when the pane is too narrow.
                            readonly property int step: cell + gap
                            readonly property bool flanked: width >= gridWidth + 2 * (backend.columns * step + 24)
                            Repeater {
                                model: canvas.flanked ? [-1, 1] : []
                                delegate: GlyphView {
                                    id: neighbour
                                    required property int modelData
                                    source: backend
                                    code: {
                                        const next = backend.code + modelData
                                        return next < 32 ? 126 : (next > 126 ? 32 : next)
                                    }
                                    dot: canvas.step
                                    ink: theme.foreground
                                    opacity: neighbourHover.containsMouse ? 0.28 : 0.13
                                    y: grid.y
                                    // By x, so "before" stays on the left of the glyph
                                    // in a right-to-left window too, like the cells.
                                    x: modelData < 0 ? grid.x - width - 24 : grid.x + grid.width + 24
                                    MouseArea {
                                        id: neighbourHover
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        onClicked: {
                                            root.forceActiveFocus()
                                            backend.selectDelta(neighbour.modelData)
                                        }
                                    }
                                }
                            }

                            Item {
                                id: grid
                                objectName: "grid"
                                width: canvas.gridWidth
                                height: canvas.gridHeight
                                anchors.centerIn: parent

                                // Column 0 is the left edge of the glyph in the file. Mirroring
                                // the cells would save a backwards letter.
                                Column {
                                    spacing: canvas.gap
                                    LayoutMirroring.enabled: false
                                    LayoutMirroring.childrenInherit: true
                                    Repeater {
                                        model: backend.rows
                                        delegate: Row {
                                            id: rowItem
                                            required property int index
                                            readonly property int row: index
                                            spacing: canvas.gap
                                            Repeater {
                                                model: backend.columns
                                                delegate: Rectangle {
                                                    required property int index
                                                    readonly property bool on: (canvas.bits[rowItem.row] || "").charAt(index) === "#"
                                                    readonly property bool cursor: backend.cursorColumn === index && backend.cursorRow === rowItem.row
                                                    width: canvas.cell
                                                    height: canvas.cell
                                                    radius: Math.min(2, theme.radius)
                                                    // The outline is this rectangle and the pixel the one
                                                    // inside it. A border on a see-through rectangle is drawn
                                                    // differently once its fill has changed, and on a scaled
                                                    // display an erased cell kept a heavier outline.
                                                    color: cursor ? theme.accent : (theme.colors.selection || theme.foreground)
                                                    Rectangle {
                                                        anchors.fill: parent
                                                        anchors.margins: parent.cursor ? 2 : 1
                                                        radius: Math.max(0, parent.radius - 1)
                                                        color: parent.on ? theme.foreground : theme.background
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }

                                Rectangle {
                                    y: (backend.baseline + 1) * (canvas.cell + canvas.gap) - canvas.gap
                                    x: -10
                                    width: parent.width + 20
                                    height: 2
                                    color: theme.accent
                                    z: 2
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    z: 3
                                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                                    preventStealing: true
                                    function at(mouse) {
                                        const step = canvas.cell + canvas.gap
                                        return {
                                            col: Math.floor(mouse.x / step),
                                            row: Math.floor(mouse.y / step)
                                        }
                                    }
                                    onPressed: function (mouse) {
                                        const hit = at(mouse)
                                        root.forceActiveFocus()
                                        backend.beginStroke()
                                        backend.paintAt(hit.col, hit.row, mouse.button === Qt.RightButton)
                                    }
                                    onPositionChanged: function (mouse) {
                                        if (!(mouse.buttons & (Qt.LeftButton | Qt.RightButton)))
                                            return
                                        const hit = at(mouse)
                                        backend.paintAt(hit.col, hit.row, (mouse.buttons & Qt.RightButton) !== 0)
                                    }
                                    onReleased: backend.endStroke()
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                text: qsTr("Accent line is the baseline")
                                color: win.dim
                                font.pixelSize: 12
                            }
                            Item { Layout.fillWidth: true }
                            Label {
                                color: win.dim
                                font.pixelSize: 12
                                text: {
                                    const unused = translator.language
                                    return qsTr("Column %1, row %2")
                                        .arg(Number(backend.cursorColumn).toLocaleString(Qt.locale(), "f", 0))
                                        .arg(Number(backend.cursorRow).toLocaleString(Qt.locale(), "f", 0))
                                }
                            }
                        }
            }
        }

        Rectangle {
            id: previewPane
            height: 256
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            color: theme.background

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: theme.colors.selection || theme.foreground
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                anchors.topMargin: 12
                spacing: 8

                // A label beside the field, not a floating placeholder: the
                // floated one is cut by the field border in Arabic.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    Label {
                        text: qsTr("Sample text")
                        color: win.dim
                        font.pixelSize: 13
                    }
                    TextField {
                        id: sampleField
                        objectName: "sample"
                        Layout.fillWidth: true
                        text: backend.sample
                        maximumLength: 400
                        Material.roundedScale: theme.radius
                        Accessible.name: qsTr("Sample text")
                        onTextEdited: backend.setSample(text)
                        Keys.onEscapePressed: root.forceActiveFocus()
                        Keys.onReturnPressed: root.forceActiveFocus()
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Label {
                        anchors.centerIn: parent
                        visible: backend.inkCount === 0
                        text: qsTr("Nothing drawn yet")
                        color: win.dim
                    }

                    Flickable {
                        id: specimen
                        anchors.fill: parent
                        visible: backend.inkCount > 0
                        clip: true
                        contentWidth: width
                        contentHeight: preview.implicitHeight
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar {
                            policy: specimen.contentHeight > specimen.height + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                            width: 6
                            padding: 1
                            background: Rectangle { color: "transparent" }
                            contentItem: Rectangle {
                                implicitWidth: 4
                                radius: Math.min(2, theme.radius)
                                color: win.dim
                                opacity: 0.85
                            }
                        }

                        Flow {
                            id: preview
                            objectName: "preview"
                            width: parent.width
                            spacing: 0
                            // The specimen follows the sample, not the window: an
                            // English pangram stays left to right in an Arabic UI.
                            readonly property bool specimenRtl: {
                                const text = backend.sample
                                for (let i = 0; i < text.length;) {
                                    const code = text.codePointAt(i)
                                    i += code > 0xFFFF ? 2 : 1
                                    if (code <= 32)
                                        continue
                                    return code >= 0x0590 && code <= 0x08FF
                                }
                                return false
                            }
                            // Words, with the space kept on the word, so a narrow
                            // window breaks after "lazy" and not in the middle of "dog".
                            readonly property var words: {
                                const text = backend.sample
                                const found = []
                                let current = ""
                                for (let i = 0; i < text.length;) {
                                    const code = text.codePointAt(i)
                                    const ch = String.fromCodePoint(code)
                                    i += code > 0xFFFF ? 2 : 1
                                    if (ch === "\n") {
                                        if (current.length)
                                            found.push(current)
                                        found.push("\n")
                                        current = ""
                                    } else {
                                        current += ch
                                        if (ch === " ") {
                                            found.push(current)
                                            current = ""
                                        }
                                    }
                                }
                                if (current.length)
                                    found.push(current)
                                return found
                            }
                            // The biggest dot that still shows the whole sample
                            // without scrolling, so a short line fills the pane
                            // and a long one stays readable.
                            function linesAt(dot) {
                                const step = backend.columns * dot
                                let count = 1
                                let x = 0
                                for (let i = 0; i < words.length; ++i) {
                                    if (words[i] === "\n") {
                                        ++count
                                        x = 0
                                        continue
                                    }
                                    const wide = words[i].length * step
                                    if (x > 0 && x + wide > specimen.width) {
                                        ++count
                                        x = 0
                                    }
                                    x += wide
                                }
                                return count
                            }
                            readonly property int dot: {
                                for (let size = 6; size > 2; --size)
                                    if (linesAt(size) * backend.rows * size <= specimen.height)
                                        return size
                                return 2
                            }
                            LayoutMirroring.enabled: specimenRtl
                            LayoutMirroring.childrenInherit: true

                            Repeater {
                                model: preview.words
                                delegate: Row {
                                    id: word
                                    required property string modelData
                                    spacing: 0
                                    width: modelData === "\n" ? preview.width : implicitWidth
                                    height: modelData === "\n" ? 1 : implicitHeight

                                    Repeater {
                                        model: word.modelData === "\n" ? 0 : word.modelData.length
                                        delegate: GlyphView {
                                            required property int index
                                            source: backend
                                            code: word.modelData.codePointAt(index)
                                            dot: preview.dot
                                            ink: theme.foreground
                                            // A character the font has no cell for takes no room.
                                            visible: code >= 32 && code <= 126
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 16

                    Button {
                        id: exportButton
                        objectName: "exportButton"
                        text: qsTr("Export")
                        highlighted: true
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.exportFont()
                        contentItem: Label {
                            text: exportButton.text
                            font: exportButton.font
                            color: theme.accentForeground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                    Label {
                        objectName: "status"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        color: backend.statusError ? (theme.colors.red || theme.foreground) : (win.dim)
                        text: {
                            const unused = translator.language
                            if (backend.status.length > 0)
                                return backend.status
                            return qsTr("%Ln glyphs", "", backend.inkCount)
                        }
                    }
                    Label {
                        text: qsTr("Space toggles · ? shortcuts")
                        color: win.dim
                        font.pixelSize: 12
                    }
                }
            }
        }
    }

    Component.onCompleted: root.forceActiveFocus()

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 16
        width: Math.min(560, win.width - 64)
        // Hug the list when it fits, with a few pixels of slack so the last
        // row is not shaved off. A fixed height clipped Arabic.
        height: Math.min(win.height - 20, helpList.contentHeight > 0 ? helpList.contentHeight + topPadding + bottomPadding + 6 : 520)
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.foreground
            radius: theme.radius
        }

        contentItem: ListView {
            id: helpList
            clip: true
            spacing: 4
            boundsBehavior: Flickable.StopAtBounds
            model: [
                { keys: "Space", action: qsTr("Toggle the pixel under the cursor") },
                { keys: "Arrows", action: qsTr("Move the cursor") },
                { keys: "Shift+Arrows", action: qsTr("Move and paint") },
                { keys: "Tab", action: qsTr("Switch between drawing and erasing") },
                { keys: "Delete", action: qsTr("Erase the pixel under the cursor") },
                { keys: "Ctrl+Backspace", action: qsTr("Clear this glyph") },
                { keys: "Ctrl+I", action: qsTr("Invert this glyph") },
                { keys: "Ctrl+H", action: qsTr("Flip horizontally") },
                { keys: "Ctrl+Shift+H", action: qsTr("Flip vertically") },
                { keys: "Alt+Arrows", action: qsTr("Shift the glyph") },
                { keys: "Page Up", action: qsTr("Previous glyph") },
                { keys: "Page Down", action: qsTr("Next glyph") },
                { keys: "A", action: qsTr("Jump to that glyph") },
                { keys: "Ctrl+N", action: qsTr("New font") },
                { keys: "Ctrl+O", action: qsTr("Open") },
                { keys: "Ctrl+S", action: qsTr("Save") },
                { keys: "Ctrl+Shift+S", action: qsTr("Save as") },
                { keys: "Ctrl+E", action: qsTr("Export a TrueType or bitmap font") },
                { keys: "Ctrl+Shift+E", action: qsTr("Install the font for this user") },
                { keys: "Ctrl+M", action: qsTr("Font name and grid") },
                { keys: "Ctrl+Z", action: qsTr("Undo") },
                { keys: "Ctrl+Shift+Z", action: qsTr("Redo") },
                { keys: "?", action: qsTr("Show or hide the shortcuts") },
                { keys: "Q", action: qsTr("Quit") }
            ]
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            ScrollBar.vertical: ScrollBar {
                id: helpBar
                // Explicit x stays on the right. Mirroring would park the bar
                // on the keys, which already sit on the right in Arabic.
                x: helpList.width - width
                policy: helpList.contentHeight > helpList.height + 2 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                width: 6
                padding: 1
                background: Rectangle { color: "transparent" }
                contentItem: Rectangle {
                    implicitWidth: 4
                    radius: Math.min(2, theme.radius)
                    color: win.dim
                    opacity: 0.85
                }
            }

            delegate: Item {
                required property var modelData
                width: ListView.view.width
                height: shortcutRow.implicitHeight

                RowLayout {
                    id: shortcutRow
                    // x is not mirrored, so the gap stays under the scrollbar.
                    x: 0
                    width: parent.width - 14
                    spacing: 16
                    LayoutMirroring.enabled: win.rightToLeft
                    LayoutMirroring.childrenInherit: true
                    Label {
                        Layout.preferredWidth: 148
                        Layout.alignment: Qt.AlignTop
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        text: modelData.action
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }

    Dialog {
        id: confirmDialog
        objectName: "confirm"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        title: qsTr("Save changes?")
        standardButtons: Dialog.NoButton
        // Cancel and Escape drop the question. Left set, the next ordinary
        // save would go on to quit or start a new font.
        onRejected: win.pending = ""
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.foreground
            radius: theme.radius
        }

        ColumnLayout {
            implicitWidth: 400
            spacing: 16
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("%1 has changes that are not saved.").arg(backend.name)
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8
                LayoutMirroring.enabled: win.rightToLeft
                Button {
                    text: qsTr("Cancel")
                    Material.roundedScale: theme.radius
                    onClicked: confirmDialog.reject()
                }
                Button {
                    text: qsTr("Discard")
                    Material.roundedScale: theme.radius
                    onClicked: {
                        confirmDialog.close()
                        win.run(win.pending)
                    }
                }
                Button {
                    id: saveButton
                    text: qsTr("Save")
                    highlighted: true
                    Material.roundedScale: theme.radius
                    onClicked: {
                        confirmDialog.close()
                        backend.save()
                    }
                    contentItem: Label {
                        text: saveButton.text
                        font: saveButton.font
                        color: theme.accentForeground
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }
    }

    Dialog {
        id: metricsDialog
        objectName: "metrics"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        title: qsTr("Font")
        standardButtons: Dialog.NoButton
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.foreground
            radius: theme.radius
        }
        onOpened: {
            nameField.text = backend.name
            columnsBox.value = backend.columns
            rowsBox.value = backend.rows
            baselineBox.value = backend.baseline
            nameField.forceActiveFocus()
        }
        onAccepted: backend.applyMetrics(nameField.text, columnsBox.value, rowsBox.value, baselineBox.value)

        ColumnLayout {
            implicitWidth: 360
            spacing: 12
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            // A label, not a floating placeholder: the floated one is cut
            // by the field border in Arabic, and the spin boxes already
            // use a label above the control.
            Label { text: qsTr("Font name") }
            TextField {
                id: nameField
                Layout.fillWidth: true
                Material.roundedScale: theme.radius
                onAccepted: metricsDialog.accept()
            }
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Columns") }
                    SpinBox {
                        id: columnsBox
                        Layout.fillWidth: true
                        from: 4
                        to: 24
                        editable: true
                        Material.roundedScale: theme.radius
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Rows") }
                    SpinBox {
                        id: rowsBox
                        Layout.fillWidth: true
                        from: 6
                        to: 24
                        editable: true
                        Material.roundedScale: theme.radius
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Baseline") }
                    SpinBox {
                        id: baselineBox
                        Layout.fillWidth: true
                        from: 0
                        to: Math.max(0, rowsBox.value - 1)
                        editable: true
                        Material.roundedScale: theme.radius
                    }
                }
                // Keeps the baseline the same width as Columns, not a short box
                // under a full-width label.
                Item { Layout.fillWidth: true }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: win.dim
                text: qsTr("The row letters sit on, counting from the top.")
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                LayoutMirroring.enabled: win.rightToLeft
                Button {
                    text: qsTr("Cancel")
                    Material.roundedScale: theme.radius
                    onClicked: metricsDialog.reject()
                }
                Button {
                    id: applyButton
                    text: qsTr("Apply")
                    highlighted: true
                    Material.roundedScale: theme.radius
                    onClicked: metricsDialog.accept()
                    contentItem: Label {
                        text: applyButton.text
                        font: applyButton.font
                        color: theme.accentForeground
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }
    }
}
