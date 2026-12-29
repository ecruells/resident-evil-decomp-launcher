import QtQuick
import QtQuick.Controls

Button {
    id: b
    property bool primary: false
    property bool quiet: false
    font.pixelSize: 15
    leftPadding: 18; rightPadding: 18; topPadding: 9; bottomPadding: 9
    opacity: enabled ? 1 : 0.4
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    contentItem: Text {
        text: b.text; font: b.font; color: Theme.text
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        radius: height / 2
        color: b.primary ? (b.down ? "#8d0b0b" : b.hovered ? "#cf1414" : Theme.redDeep)
             : b.quiet ? (b.hovered ? "#22ffffff" : "transparent")
             : (b.down ? "#2a2a2a" : b.hovered ? "#555555" : Theme.raised)
        border.width: b.visualFocus ? 2 : 0
        border.color: "#ffffff"
    }
}
