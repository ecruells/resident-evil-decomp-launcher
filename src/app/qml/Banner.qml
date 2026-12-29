import QtQuick
import QtQuick.Layouts

// A line the player has to notice: kind = info, warn, bad, good.
Rectangle {
    id: b
    property string kind: "info"
    property string text: ""
    property string action: ""
    signal acted()
    readonly property color tone: kind === "warn" ? Theme.warn : kind === "bad" ? Theme.bad : kind === "good" ? Theme.good : Theme.line
    visible: text !== ""
    Layout.fillWidth: true
    implicitHeight: row.implicitHeight + 20
    radius: 8
    color: Qt.rgba(tone.r, tone.g, tone.b, 0.13)
    border.color: Qt.rgba(tone.r, tone.g, tone.b, 0.55)
    RowLayout {
        id: row
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
        spacing: 12
        Text { text: b.text; color: Theme.text; font.pixelSize: 14; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Btn { visible: b.action !== ""; text: b.action; onClicked: b.acted() }
    }
}
