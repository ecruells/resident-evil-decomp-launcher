import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Launcher

Item {
    id: page
    signal setup(int step)
    property string problem: ""
    readonly property var modes: Game.modes
    readonly property int current: {
        for (let i = 0; i < modes.length; ++i) if (modes[i].id === Game.mode) return i
        return 0
    }
    readonly property var mode: modes.length ? modes[current] : { id: "OG", line: "" }
    readonly property real s: Math.min(width / 1200, height / 758)

    function move(by) {
        if (count < 2) return
        problem = ""
        slot += by   // first, so that settle() finds nothing to do
        Game.mode = modes[wrap(slot)].id
        slide.to = slot
        slide.restart()
        Game.playSelectSound()
    }
    focus: visible
    Keys.onLeftPressed: move(-1)
    Keys.onRightPressed: move(1)
    Keys.onReturnPressed: go.clicked()

    Text {
        visible: page.modes.length > 1
        anchors { top: parent.top; topMargin: 26 * page.s; horizontalCenter: parent.horizontalCenter }
        text: "Select a game mode"
        font.family: Theme.title; font.pixelSize: 62 * page.s
        color: Theme.text
    }

    component Arrow: AbstractButton {
        id: arrow
        property bool back: false
        visible: page.modes.length > 1
        anchors.verticalCenter: logo.verticalCenter
        width: 70 * page.s; height: 110 * page.s
        Accessible.name: back ? "Previous mode" : "Next mode"
        onClicked: page.move(back ? -1 : 1)
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        contentItem: Canvas {
            opacity: arrow.hovered || arrow.visualFocus ? 1 : 0.85
            onPaint: {
                const c = getContext("2d"), w = width, h = height, m = 0.16
                c.reset(); c.fillStyle = "white"; c.beginPath()
                if (arrow.back) { c.moveTo(w * 0.8, h * m); c.lineTo(w * 0.8, h * (1 - m)); c.lineTo(w * 0.2, h / 2) }
                else { c.moveTo(w * 0.2, h * m); c.lineTo(w * 0.2, h * (1 - m)); c.lineTo(w * 0.8, h / 2) }
                c.closePath(); c.fill()
            }
        }
    }
    Arrow { back: true; x: 70 * page.s }
    Arrow { x: page.width - width - 70 * page.s }

    // The logos sit side by side on an endless strip, one per mode: `slot` is the
    // place chosen and `pos` the one in view, which slides after it.
    property int slot: 0
    property real pos: 0
    readonly property int count: modes.length
    function wrap(n) { return count ? ((n % count) + count) % count : 0 }
    // Changed from elsewhere (an installation, the game itself): no slide.
    function settle() { if (wrap(slot) !== current) { slide.stop(); slot = current; pos = current } }
    onCurrentChanged: settle()
    onCountChanged: settle()
    Component.onCompleted: settle()
    NumberAnimation { id: slide; target: page; property: "pos"; duration: 380; easing.type: Easing.OutCubic }

    // The logo: the edition in the wide face, as broad as the title under it.
    component Logo: Item {
        id: one
        property string line
        width: 770 * page.s
        height: 250 * page.s
        Text {
            id: edition
            visible: one.line !== ""
            text: one.line
            font.family: Theme.wide; font.pixelSize: 72 * page.s
            color: "#5c5c5c"
            anchors { horizontalCenter: parent.horizontalCenter; bottom: titleText.top; bottomMargin: -78 * page.s }
            transform: Scale { origin.x: edition.width / 2; xScale: one.width / Math.max(1, edition.implicitWidth) }
        }
        Text {
            id: titleText
            text: Game.japanese ? "BIOHAZARD" : "RESIDENT EVIL"
            font.family: Theme.title; font.pixelSize: 232 * page.s
            color: Theme.red
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: -30 * page.s }
            transform: Scale { origin.x: titleText.width / 2; xScale: one.width / Math.max(1, titleText.implicitWidth) }
        }
    }
    Item {
        id: logo
        width: 770 * page.s
        height: 250 * page.s
        anchors { horizontalCenter: parent.horizontalCenter; verticalCenter: parent.verticalCenter; verticalCenterOffset: -56 * page.s }
        Item {   // the window on the strip, from arrow to arrow
            id: strip
            anchors { fill: parent; leftMargin: -65 * page.s; rightMargin: -65 * page.s; topMargin: -100 * page.s; bottomMargin: -60 * page.s }
            clip: true
            Repeater {
                model: 2
                Logo {
                    required property int index
                    readonly property int place: Math.floor(page.pos) + index
                    readonly property real away: place - page.pos
                    x: 65 * page.s + away * strip.width
                    y: 100 * page.s
                    visible: Math.abs(away) < 1
                    opacity: 1 - Math.abs(away)
                    line: page.count ? page.modes[page.wrap(place)].line : ""
                }
            }
        }
    }

    ColumnLayout {
        anchors { top: logo.bottom; topMargin: 64 * page.s; horizontalCenter: parent.horizontalCenter }
        spacing: 16
        Button {
            id: go
            readonly property bool ready: Game.installed
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 314 * page.s; Layout.preferredHeight: 74 * page.s
            enabled: !Game.running && !Setup.running
            text: !ready ? "INSTALL" : Game.running ? "RUNNING" : "PLAY"
            onClicked: {
                if (!ready) page.setup(0)
                else page.problem = Game.play(page.mode.id)
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            contentItem: Text {
                text: go.text; color: Theme.text; font.family: Theme.wide; font.pixelSize: 42 * page.s
                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                transform: Scale { origin.x: 157 * page.s; xScale: 1.2 }
            }
            background: Rectangle {
                radius: height / 2
                color: !go.enabled ? "#4a4a4a" : go.down ? "#666666" : go.hovered ? Theme.redDeep : "#808080"
                Behavior on color { ColorAnimation { duration: 120 } }
                border.width: go.visualFocus ? 3 : 0; border.color: "white"
            }
        }
        AbstractButton {
            id: lang
            visible: Game.installed && Game.languages.length > 1
            Layout.alignment: Qt.AlignHCenter
            padding: 6
            Accessible.name: "Language"
            onClicked: langMenu.popup()
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            contentItem: Row {
                spacing: 8
                Text { text: { const l = Game.languages.find(x => x.id === Game.language); return l ? l.name : "" }
                       color: lang.hovered || lang.visualFocus ? Theme.text : Theme.dim; font.pixelSize: 16 }
                Text { text: "▾"; color: Theme.dim; font.pixelSize: 16 }
            }
            Menu {
                id: langMenu
                Repeater { model: Game.languages; MenuItem { required property var modelData; text: modelData.name; checkable: true; checked: modelData.id === Game.language; onTriggered: Game.language = modelData.id } }
            }
        }
    }

    // A config.ini key that is 0 or 1, as a check box. The game writes the file
    // when it closes, so nothing can be changed while it runs.
    component Quick: Check {
        property string section
        property string key
        property string fallback: "0"
        boxRight: true
        property bool on: false
        function read() { on = Game.setting(section, key, fallback) !== "0" }
        checked: on
        onToggled: Game.setSetting(section, key, checked ? "1" : "0")
        Component.onCompleted: read()
        Connections { target: Game; function onChanged() { read() } }
    }

    ColumnLayout {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 26 }
        spacing: 10
        ColumnLayout {
            visible: Game.installed
            Layout.alignment: Qt.AlignRight
            Layout.fillWidth: false
            Layout.preferredWidth: 180
            spacing: 2
            Quick {
                // The western Saturn release has no other rules.
                readonly property bool always: page.mode.id === "SATURN" && !Game.japanese
                section: "Game"; key: "WesternDifficulty"
                text: "Western difficulty"
                note: always ? "Always on in this mode" : ""
                checked: on || always
                enabled: !always && !Game.running
            }
            Quick {
                readonly property bool there: Game.features.some(f => f.id === "hd" && f.installed)
                section: "Textures"; key: "HdTextures"; fallback: "1"
                text: "HD mode"
                note: there ? "" : "Needs an HD pack"
                checked: on && there
                enabled: there && !Game.running
            }
        }
        Banner { kind: "bad"; text: page.problem }
        Banner {
            kind: "warn"
            text: Game.installed && !Game.buildCompatible
                ? "The installed game build (" + Game.version + ") is older than its assets and cannot read them. "
                  + "Update the game, or choose a newer local build in Setup > General." : ""
            action: Setup.running ? "" : "Update game"
            onActed: { Setup.updateBuild(); page.setup(7) }
        }
        Banner {
            text: Game.buildCompatible && Updater.gameAvailable ? "Version " + Updater.gameLatest + " of the game is available." : ""
            action: Setup.running ? "" : "Update game"
            onActed: { Setup.updateBuild(); page.setup(7) }
        }
        Banner {
            text: Updater.available ? "Version " + Updater.latest + " of the launcher is available." : ""
            action: Updater.busy ? "" : "Update launcher"
            onActed: Updater.install()
        }
        Text { Layout.alignment: Qt.AlignRight; visible: Game.hasBuild; text: "Game " + Game.version + "   ·   Launcher " + Updater.version; color: "#909090"; font.pixelSize: 13 }
    }
}
