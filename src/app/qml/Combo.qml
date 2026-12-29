import QtQuick
import QtQuick.Controls

ComboBox {
    id: c
    implicitWidth: 200; implicitHeight: 36
    font.pixelSize: 15
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    contentItem: Text { leftPadding: 16; text: c.displayText; color: Theme.text; font: c.font; verticalAlignment: Text.AlignVCenter }
    indicator: Text { anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter } text: "▾"; color: Theme.dim; font.pixelSize: 15 }
    background: Rectangle { radius: 18; color: c.hovered ? "#555555" : Theme.raised; border.width: c.visualFocus ? 2 : 0; border.color: "white" }
    delegate: ItemDelegate {
        id: d
        required property var modelData
        required property int index
        width: c.width
        contentItem: Text { text: d.modelData[c.textRole]; color: Theme.text; font.pixelSize: 15; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { color: d.hovered || c.highlightedIndex === d.index ? Theme.redDeep : "transparent" }
    }
    popup: Popup {
        y: c.height + 4; width: c.width; padding: 4
        implicitHeight: Math.min(contentItem.implicitHeight + 8, 320)
        contentItem: ListView { clip: true; implicitHeight: contentHeight; model: c.popup.visible ? c.delegateModel : null; ScrollBar.vertical: ScrollBar { } }
        background: Rectangle { color: Theme.bar; radius: 10; border.color: "#5a5a5a" }
    }
}
