import QtQuick

// One glyph, painted from rows of "." and "#". Off pixels stay transparent
// rather than invisible, because a Row drops invisible children and the
// letter would collapse. Mirroring is off: column 0 is the left edge of
// the glyph in the file, even when the window reads right to left.
Item {
    id: bits
    property var rows: []
    property int dot: 2
    property color ink: theme.foreground

    readonly property int columns: rows && rows.length ? String(rows[0]).length : 0
    implicitWidth: columns * dot
    implicitHeight: (rows ? rows.length : 0) * dot
    width: implicitWidth
    height: implicitHeight

    Column {
        spacing: 0
        LayoutMirroring.enabled: false
        LayoutMirroring.childrenInherit: true

        Repeater {
            model: bits.rows || []
            delegate: Row {
                id: pixelRow
                required property string modelData
                spacing: 0
                LayoutMirroring.enabled: false

                Repeater {
                    model: pixelRow.modelData.length
                    delegate: Rectangle {
                        required property int index
                        width: bits.dot
                        height: bits.dot
                        color: pixelRow.modelData.charAt(index) === "#" ? bits.ink : "transparent"
                    }
                }
            }
        }
    }
}
