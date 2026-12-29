import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Launcher

// The outfit manager: who, what they can wear, and the model as the game draws it.
Item {
    id: page
    property int who: 0
    property string looking: ""     // the outfit on show, "" = the one worn
    property string problem: ""
    signal setup(int step)
    onVisibleChanged: if (visible) Game.refresh()
    onWhoChanged: { looking = ""; problem = "" }

    readonly property var character: Outfits.characters.length ? Outfits.characters[who] : { name: "", selected: "", outfits: [] }
    readonly property var shown: character.outfits.find(o => o.id === (looking || character.selected))
                                 || character.outfits[0] || { id: "", name: "", model: "", skin: "", locked: "", release: true }

    ColumnLayout {
        anchors { fill: parent; leftMargin: 44; rightMargin: 44; topMargin: 14; bottomMargin: 26 }
        spacing: 12
        Text { Layout.alignment: Qt.AlignHCenter; text: "Outfits"; font.family: Theme.title; font.pixelSize: 72; color: Theme.text }
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            radius: 28; color: Theme.panel

            Banner { visible: !Game.hasBase; anchors { left: parent.left; right: parent.right; top: parent.top; margins: 30 }
                     text: "Install the base game first."; action: "Setup"; onActed: page.setup(0) }

            RowLayout {
                visible: Game.hasBase
                anchors { fill: parent; margins: 30 }
                spacing: 28
                ColumnLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    Layout.preferredWidth: 640
                    spacing: 16
                    RowLayout {
                        Layout.fillWidth: true
                        Choice { options: Outfits.characters.map((c, i) => ({ id: i, name: c.name })); value: page.who; onPicked: id => page.who = id }
                        Item { Layout.fillWidth: true }
                        Btn { text: "Add outfit…"; onClicked: { page.problem = ""; pick.open() } }
                    }
                    Banner { kind: "bad"; text: page.problem }
                    Banner { kind: "warn"; text: Game.running ? "The game is running: it takes the outfit chosen here the next time it starts." : "" }
                    Flickable {
                        id: scroll
                        Layout.fillWidth: true; Layout.fillHeight: true
                        contentHeight: cards.implicitHeight
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { }
                        Grid {
                            id: cards
                            width: scroll.width - 16
                            columns: Math.max(2, Math.floor(width / 150))
                            spacing: 12
                            Repeater {
                                model: page.character.outfits
                                AbstractButton {
                                    id: card
                                    required property var modelData
                                    readonly property bool worn: modelData.id === page.character.selected
                                    readonly property bool here: modelData.id === page.shown.id
                                    width: (cards.width - (cards.columns - 1) * cards.spacing) / cards.columns
                                    height: 214
                                    Accessible.name: modelData.name + (worn ? ", worn" : modelData.locked ? ", locked" : "")
                                    onClicked: {
                                        page.problem = ""
                                        const id = modelData.id
                                        page.looking = id
                                        if (!modelData.locked && !worn) Outfits.wear(page.who, id)
                                    }
                                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                                    background: Rectangle {
                                        radius: 14
                                        color: card.hovered ? "#333333" : Theme.field
                                        border.width: card.worn || card.here || card.visualFocus ? 2 : 1
                                        border.color: card.worn ? Theme.red : card.here || card.visualFocus ? "white" : "#4a4a4a"
                                    }
                                    contentItem: Item {
                                        ModelView {
                                            anchors { top: parent.top; bottom: label.top; left: parent.left; right: parent.right; margins: 6 }
                                            model: card.modelData.model; skin: card.modelData.skin; yaw: 0.04
                                            opacity: card.modelData.locked ? 0.3 : 1
                                        }
                                        Text { id: label; anchors { bottom: parent.bottom; bottomMargin: 8; left: parent.left; right: parent.right; margins: 8 }
                                               text: card.modelData.name; color: card.worn ? Theme.text : Theme.dim; font.pixelSize: 15; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight }
                                        Text { anchors { top: parent.top; right: parent.right; margins: 10 }
                                               text: card.worn ? "✓" : card.modelData.locked ? "Locked" : ""; color: card.worn ? Theme.text : Theme.dim; font.pixelSize: card.worn ? 18 : 12; font.bold: card.worn }
                                    }
                                }
                            }
                        }
                    }
                }
                Rectangle { Layout.preferredWidth: 2; Layout.fillHeight: true; color: "#e0e0e0" }
                ColumnLayout {
                    Layout.preferredWidth: 380; Layout.maximumWidth: 460; Layout.fillWidth: true; Layout.fillHeight: true
                    spacing: 10
                    ModelView {
                        id: big
                        Layout.fillWidth: true; Layout.fillHeight: true
                        model: page.shown.model; skin: page.shown.skin
                        alive: page.visible; held: turn.active
                        DragHandler {
                            id: turn
                            target: null
                            property real from: 0
                            onActiveChanged: if (active) from = big.yaw
                            onActiveTranslationChanged: if (active) big.yaw = from + activeTranslation.x / 420
                        }
                        HoverHandler { cursorShape: turn.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor }
                    }
                    Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: page.shown.name; color: Theme.text; font.pixelSize: 24; elide: Text.ElideRight }
                    Text {
                        Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                        color: Theme.dim; font.pixelSize: 14
                        text: page.shown.locked ? page.shown.locked
                            : page.shown.id === "default" ? "The game decides, as in each release: the usual outfit, the Director's Cut's own in its ADVANCED game, or what was picked in the wardrobe."
                            : "Worn in every game mode, whatever the wardrobe says."
                    }
                    Btn { Layout.alignment: Qt.AlignHCenter; visible: !page.shown.release; text: "Remove…"; onClicked: removing.open() }
                }
            }
        }
    }

    FileDialog {
        id: pick
        title: "Add an outfit for " + page.character.name
        nameFilters: ["Character models (*.emd *.EMD)", "All files (*)"]
        onAccepted: {
            const r = Outfits.open(page.who, selectedFile)
            if (r.error) { page.problem = r.error + "."; return }
            nameField.text = r.name
            naming.open()
        }
    }

    component Ask: Dialog {
        anchors.centerIn: parent
        modal: true
        width: 460
        background: Rectangle { color: Theme.bar; radius: 16; border.color: Theme.line }
    }
    Ask {
        id: naming
        onOpened: { nameField.forceActiveFocus(); nameField.selectAll() }
        function done_() {
            const r = Outfits.add(page.who, nameField.text)
            close()
            if (r.error) { page.problem = r.error; return }
            Outfits.wear(page.who, r.id)
            page.looking = r.id
        }
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: "Name this outfit for " + page.character.name; color: Theme.text; font.pixelSize: 17 }
            TextField {
                id: nameField
                Layout.fillWidth: true
                maximumLength: 40
                color: Theme.text; font.pixelSize: 15; leftPadding: 14; topPadding: 9; bottomPadding: 9
                selectByMouse: true
                onAccepted: naming.done_()
                background: Rectangle { radius: 8; color: Theme.field; border.color: nameField.activeFocus ? "#ffffff" : "#5a5a5a" }
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                Btn { text: "Cancel"; onClicked: naming.close() }
                Btn { text: "Add"; primary: true; onClicked: naming.done_() }
            }
        }
    }
    Ask {
        id: removing
        contentItem: ColumnLayout {
            spacing: 18
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 17
                   text: "Remove \"" + page.shown.name + "\" from " + page.character.name + "'s outfits? Its files are deleted from the game folder." }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                Btn { text: "Keep it"; onClicked: removing.close() }
                Btn { text: "Remove"; primary: true; onClicked: { const id = page.shown.id; page.looking = ""; page.problem = Outfits.remove(page.who, id); removing.close() } }
            }
        }
    }
}
