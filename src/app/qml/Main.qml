import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Launcher

Window {
    id: win
    width: 1200; height: 860
    minimumWidth: 900; minimumHeight: 640
    visible: true
    title: "Resident Evil Launcher"
    color: "#0d0d0d"
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowSystemMenuHint | Qt.WindowMinMaxButtonsHint
    property string page: Game.installed || startPage !== "play" ? startPage : "play"
    readonly property bool maximized: visibility === Window.Maximized

    function openSetup(step) { setupPage.step = step; page = "setup" }

    onClosing: close => {
        if (Setup.running) { close.accepted = false; page = "setup"; leaveDialog.open() }
    }

    Image {
        anchors.fill: parent
        source: "qrc:/art/background.jpg"
        fillMode: Image.PreserveAspectCrop
        opacity: 0.55
    }
    Rectangle { anchors.fill: parent; color: "#000000"; opacity: win.page === "play" ? 0.25 : 0.55; Behavior on opacity { NumberAnimation { duration: 200 } } }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {   // title bar
            Layout.fillWidth: true
            Layout.preferredHeight: 44
            color: Theme.bar
            Text { anchors { left: parent.left; leftMargin: 30; verticalCenter: parent.verticalCenter }
                   text: win.title; color: Theme.text; font.pixelSize: 16 }
            TapHandler { onDoubleTapped: win.maximized ? win.showNormal() : win.showMaximized(); gesturePolicy: TapHandler.DragThreshold }
            DragHandler { target: null; onActiveChanged: if (active) win.startSystemMove() }
            Row {
                anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
                Repeater {
                    model: [{ t: "–", n: "Minimize", f: () => win.showMinimized() },
                            { t: win.maximized ? "❐" : "▢", n: "Maximize", f: () => win.maximized ? win.showNormal() : win.showMaximized() },
                            { t: "✕", n: "Close", f: () => win.close() }]
                    Rectangle {
                        required property var modelData
                        width: 50; height: parent.height
                        color: m.containsMouse ? (modelData.n === "Close" ? Theme.redDeep : "#333333") : "transparent"
                        Accessible.role: Accessible.Button; Accessible.name: modelData.n
                        Text { anchors.centerIn: parent; text: modelData.t; color: Theme.text; font.pixelSize: 15 }
                        MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; onClicked: modelData.f() }
                    }
                }
            }
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
        Rectangle {   // navigation
            Layout.fillWidth: true
            Layout.preferredHeight: 54
            color: "#b0141414"
            component Nav: AbstractButton {
                id: nav
                property string page
                property string icon_
                height: 54
                leftPadding: 14; rightPadding: 14
                onClicked: win.page = page
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                contentItem: Row {
                    spacing: 9
                    Image { anchors.verticalCenter: parent.verticalCenter; source: nav.icon_; sourceSize: Qt.size(22, 22); opacity: label.opacity }
                    Text { id: label; anchors.verticalCenter: parent.verticalCenter; text: nav.text; color: Theme.text; font.pixelSize: 23
                           opacity: win.page === nav.page || nav.hovered || nav.visualFocus ? 1 : 0.6 }
                }
                background: Item { Rectangle { visible: win.page === nav.page; anchors { bottom: parent.bottom; left: parent.left; right: parent.right } height: 3; color: Theme.red } }
            }
            Row {
                anchors { left: parent.left; leftMargin: 20 }
                Nav { text: "Play"; page: "play"; icon_: "qrc:/art/play.svg" }
                Nav { text: "Setup"; page: "setup"; icon_: "qrc:/art/setup.svg" }
                Nav { text: "Outfits"; page: "outfits"; icon_: "qrc:/art/outfits.svg" }
            }
            Nav { anchors { right: parent.right; rightMargin: 14 } text: "Settings"; page: "settings"; icon_: "qrc:/art/settings.svg" }
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 3; color: Theme.line }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            PlayPage { anchors.fill: parent; visible: win.page === "play"; onSetup: step => win.openSetup(step) }
            SetupPage { id: setupPage; anchors.fill: parent; visible: win.page === "setup"; step: startStep; onDone: win.page = "play" }
            OutfitsPage { anchors.fill: parent; visible: win.page === "outfits"; who: startStep < 3 ? startStep : 0; onSetup: step => win.openSetup(step) }
            SettingsPage { anchors.fill: parent; visible: win.page === "settings"; section: startSection; onSetup: step => win.openSetup(step); onOutfits: win.page = "outfits" }
        }
    }

    // Frameless: the edges resize.
    Repeater {
        model: [{ e: Qt.LeftEdge, c: Qt.SizeHorCursor }, { e: Qt.RightEdge, c: Qt.SizeHorCursor },
                { e: Qt.BottomEdge, c: Qt.SizeVerCursor }, { e: Qt.TopEdge, c: Qt.SizeVerCursor },
                { e: Qt.BottomEdge | Qt.RightEdge, c: Qt.SizeFDiagCursor }, { e: Qt.BottomEdge | Qt.LeftEdge, c: Qt.SizeBDiagCursor }]
        MouseArea {
            required property var modelData
            readonly property bool l: modelData.e & Qt.LeftEdge
            readonly property bool r: modelData.e & Qt.RightEdge
            readonly property bool t: modelData.e & Qt.TopEdge
            readonly property bool b: modelData.e & Qt.BottomEdge
            readonly property bool corner: b && (l || r)
            enabled: !win.maximized
            x: r ? win.width - width : 0
            y: b ? win.height - height : 0
            width: corner ? 12 : l || r ? 5 : win.width
            height: corner ? 12 : t || b ? 5 : win.height
            cursorShape: enabled ? modelData.c : Qt.ArrowCursor
            onPressed: win.startSystemResize(modelData.e)
        }
    }

    Dialog {
        id: leaveDialog
        anchors.centerIn: parent
        modal: true
        width: 440
        background: Rectangle { color: Theme.bar; radius: 16; border.color: Theme.line }
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: "An installation is running. Stop it and quit?"; color: Theme.text; font.pixelSize: 17; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                Btn { text: "Keep installing"; onClicked: leaveDialog.close() }
                Btn { text: "Stop and quit"; primary: true; onClicked: { quitting.running = true; Setup.cancel(); leaveDialog.close() } }
            }
        }
    }
    Timer { id: quitting; interval: 200; repeat: true; onTriggered: if (!Setup.running) Qt.quit() }
}
