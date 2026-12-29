import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A check box with an explanation under its label.
AbstractButton {
    id: c
    property string note: ""
    property bool boxRight: false   // the box after the label, both against the right edge
    checkable: true
    Layout.fillWidth: true
    implicitHeight: row.implicitHeight + 10
    opacity: enabled ? 1 : 0.45
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    contentItem: Item {
        RowLayout {
            id: row
            layoutDirection: c.boxRight ? Qt.RightToLeft : Qt.LeftToRight
            width: parent.width
            anchors.verticalCenter: parent.verticalCenter
            spacing: 12
            Rectangle {
                Layout.preferredWidth: 22; Layout.preferredHeight: 22
                Layout.alignment: Qt.AlignTop
                radius: 5
                color: c.checked ? Theme.redDeep : Theme.field
                border.color: c.visualFocus ? "#ffffff" : c.checked ? Theme.redDeep : Theme.line
                border.width: c.visualFocus ? 2 : 1
                Text { anchors.centerIn: parent; text: "✓"; color: "white"; font.pixelSize: 15; font.bold: true; visible: c.checked }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text { text: c.text; horizontalAlignment: c.boxRight ? Text.AlignRight : Text.AlignLeft; color: Theme.text; font.pixelSize: 16; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                Text { text: c.note; horizontalAlignment: c.boxRight ? Text.AlignRight : Text.AlignLeft; visible: text !== ""; color: Theme.dim; font.pixelSize: 13; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            }
        }
    }
}
