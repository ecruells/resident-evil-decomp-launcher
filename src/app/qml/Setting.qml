import QtQuick
import QtQuick.Layouts

// One setting: its name and note on the left, the control on the right, and
// what is missing for it underneath.
ColumnLayout {
    id: s
    property string title: ""
    property string note: ""
    property string missing: ""
    default property alias control: slot.data
    Layout.fillWidth: true
    spacing: 6
    RowLayout {
        Layout.fillWidth: true
        spacing: 20
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text { text: s.title; color: Theme.text; font.pixelSize: 16; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            Text { text: s.note; visible: text !== ""; color: Theme.dim; font.pixelSize: 13; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        }
        Item { id: slot; implicitWidth: childrenRect.width; implicitHeight: childrenRect.height }
    }
    Banner { kind: "warn"; text: s.missing }
    Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; Layout.bottomMargin: 4; height: 1; color: "#444444" }
}
