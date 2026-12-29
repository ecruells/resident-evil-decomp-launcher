import QtQuick

// One of a few: options are {id, name}.
Rectangle {
    id: r
    property var options: []
    property var value
    signal picked(var id)
    implicitWidth: row.width + 6
    implicitHeight: 38
    radius: 19
    color: Theme.field
    opacity: enabled ? 1 : 0.45
    Row {
        id: row
        x: 3; y: 3
        Repeater {
            model: r.options
            Rectangle {
                required property var modelData
                readonly property bool on: modelData.id === r.value
                width: label.implicitWidth + 30; height: 32; radius: 16
                color: on ? Theme.redDeep : area.containsMouse ? Theme.raised : "transparent"
                activeFocusOnTab: true
                border.width: activeFocus ? 2 : 0; border.color: "white"
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.name
                Accessible.checked: on
                Keys.onSpacePressed: r.picked(modelData.id)
                Keys.onReturnPressed: r.picked(modelData.id)
                Text { id: label; anchors.centerIn: parent; text: modelData.name; color: parent.on ? "white" : Theme.dim; font.pixelSize: 14 }
                MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: r.picked(modelData.id) }
            }
        }
    }
}
