import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// A file or folder of the setup (Source), typed, browsed for or dropped, with
// what it turned out to be underneath.
ColumnLayout {
    id: p
    property var source
    property string label: ""
    property string hint: ""
    property bool files: true
    property bool folders: false
    property var filters: ["Disc images (*.chd *.cue *.bin *.iso *.img)", "All files (*)"]
    Layout.fillWidth: true
    spacing: 6

    Text { visible: p.label !== ""; text: p.label; color: Theme.text; font.pixelSize: 16 }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        TextField {
            id: field
            Layout.fillWidth: true
            text: p.source ? p.source.path : ""
            placeholderText: p.hint
            placeholderTextColor: "#8a8a8a"
            color: Theme.text
            font.pixelSize: 14
            leftPadding: 14; rightPadding: 34; topPadding: 9; bottomPadding: 9
            selectByMouse: true
            onEditingFinished: if (p.source) p.source.path = text
            background: Rectangle {
                radius: 8; color: Theme.field
                border.width: drop.containsDrag || field.activeFocus ? 2 : 1
                border.color: drop.containsDrag ? Theme.red : field.activeFocus ? "#ffffff" : "#5a5a5a"
            }
            Text {
                visible: field.text !== ""
                anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                text: "✕"; color: clear.containsMouse ? "white" : Theme.dim; font.pixelSize: 14
                MouseArea { id: clear; anchors.fill: parent; anchors.margins: -6; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: p.source.clear() }
            }
        }
        Btn { visible: p.files; text: p.folders ? "Disc image…" : "Browse…"; onClicked: fileDialog.open() }
        Btn { visible: p.folders; text: p.files ? "Folder…" : "Browse…"; onClicked: folderDialog.open() }
    }
    RowLayout {
        visible: p.source && p.source.state !== ""
        spacing: 8
        BusyIndicator { visible: p.source && p.source.state === "checking"; running: visible; Layout.preferredWidth: 18; Layout.preferredHeight: 18; palette.dark: "white" }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 14
            text: !p.source ? "" : p.source.state === "checking" ? "Reading…"
                : p.source.state === "ok" ? "✓  " + p.source.title
                : (p.source.title !== "" ? p.source.title + ". " : "") + p.source.message
            color: !p.source || p.source.state === "checking" ? Theme.dim : p.source.state === "ok" ? Theme.good : Theme.bad
        }
    }
    Banner { kind: "warn"; text: p.source && p.source.state === "ok" ? p.source.message : "" }

    DropArea { id: drop; parent: field; anchors.fill: parent; onDropped: d => { if (d.hasUrls) p.source.path = d.urls[0] } }
    FileDialog { id: fileDialog; nameFilters: p.filters; onAccepted: p.source.path = selectedFile }
    FolderDialog { id: folderDialog; onAccepted: p.source.path = selectedFolder }
}
