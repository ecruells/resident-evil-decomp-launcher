import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Launcher

Item {
    id: page
    property int step: 0
    signal done()

    readonly property var steps: ["General", "Base game", "Director's Cut", "Dual Shock", "Saturn", "Deadly Silence", "HD packs", "Install"]
    readonly property int last: 7
    // The mandatory steps hold back everything after them.
    readonly property int reachable: !Setup.generalReady ? 0 : !Setup.baseReady ? 1 : last
    function filled(i) {
        switch (i) {
        case 0: return Setup.generalReady
        case 1: return Setup.base.ok || Game.hasBase
        case 2: return Setup.dc.ok || Game.feature("dc")
        case 3: return Setup.ds.ok || (Setup.dc.dualShock && Setup.dsEnabled) || Game.feature("vibration") || Game.feature("dsmusic")
        case 4: return Setup.saturn.ok || Game.feature("saturn")
        case 6: return Setup.hdZip.ok || Setup.hdHires.ok || Setup.hdMovie.ok || Setup.hdDc.ok || Game.feature("hd")
        }
        return false
    }
    onStepChanged: scroll.contentY = 0

    // --- while it runs, and when it is over ---------------------------------
    readonly property bool busy: Setup.running || Setup.result !== ""

    ColumnLayout {
        anchors { fill: parent; leftMargin: 44; rightMargin: 44; topMargin: 14; bottomMargin: 26 }
        spacing: 12

        Text {
            Layout.alignment: Qt.AlignHCenter
            text: page.busy ? (Setup.running ? "Installing" : Setup.result === "ok" ? "All set" : Setup.result === "cancelled" ? "Stopped" : "Something went wrong") : "Setup game"
            font.family: Theme.title; font.pixelSize: 72; color: Theme.text
        }

        // Steps
        Row {
            id: rail
            visible: !page.busy
            Layout.fillWidth: true
            readonly property real cell: width / page.steps.length
            Repeater {
                model: page.steps
                AbstractButton {
                    id: st
                    required property int index
                    required property string modelData
                    readonly property bool here: index === page.step
                    width: rail.cell; height: 54
                    enabled: index <= page.reachable
                    opacity: enabled ? 1 : 0.4
                    onClicked: page.step = index
                    Accessible.name: modelData
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    contentItem: Item {
                        Rectangle { visible: st.index > 0; x: 0; y: 14; width: parent.width / 2 - 18; height: 2; color: "#5a5a5a" }
                        Rectangle { visible: st.index < page.last; x: parent.width / 2 + 18; y: 14; width: parent.width / 2 - 18; height: 2; color: "#5a5a5a" }
                        Rectangle {
                            x: parent.width / 2 - 14; y: 1; width: 28; height: 28; radius: 14
                            color: st.here ? Theme.redDeep : Theme.raised
                            border.color: st.here || st.visualFocus ? "white" : "#6a6a6a"
                            Text { anchors.centerIn: parent; color: "white"; font.pixelSize: 14; text: !st.here && page.filled(st.index) ? "✓" : st.index + 1 }
                        }
                        Text { y: 34; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: st.modelData; color: st.here ? Theme.text : Theme.dim; font.pixelSize: 13; elide: Text.ElideRight }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 28
            color: Theme.panel

            // ---- progress ----
            ColumnLayout {
                visible: page.busy
                anchors { fill: parent; margins: 36 }
                spacing: 16
                Text { Layout.fillWidth: true; text: Setup.running ? (Setup.task !== "" ? Setup.task : "Starting") : Setup.result === "ok" ? "Everything was installed." : Setup.result === "cancelled" ? "The installation was stopped. What was already finished stays installed; run it again to continue." : Setup.error
                       color: Setup.result === "error" ? Theme.bad : Theme.text; font.pixelSize: 21; wrapMode: Text.WordWrap }
                Rectangle {
                    Layout.fillWidth: true; Layout.preferredHeight: 16; radius: 8; color: Theme.field
                    Rectangle { height: parent.height; radius: 8; color: Setup.result === "ok" ? Theme.good : Theme.red; width: Math.max(height, parent.width * (Setup.result === "ok" ? 1 : Setup.progress)); Behavior on width { NumberAnimation { duration: 250 } } }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Text { Layout.fillWidth: true; text: Setup.running ? Setup.detail : ""; color: Theme.dim; font.pixelSize: 14; elide: Text.ElideRight }
                    Text { text: Math.floor(Setup.progress * 100) + " %"; visible: Setup.running; color: Theme.dim; font.pixelSize: 14 }
                }
                Btn { quiet: true; text: (logBox.shown ? "▾  Hide" : "▸  Show") + " details"; onClicked: logBox.shown = !logBox.shown }
                Rectangle {
                    id: logBox
                    property bool shown: false
                    visible: shown
                    Layout.fillWidth: true; Layout.fillHeight: true
                    radius: 8; color: Theme.field; clip: true
                    ListView {
                        id: logView
                        anchors { fill: parent; margins: 12 }
                        model: Setup.log
                        property bool follow: true
                        onMovementEnded: follow = atYEnd
                        onCountChanged: if (follow) Qt.callLater(positionViewAtEnd)
                        ScrollBar.vertical: ScrollBar { }
                        delegate: Text { required property string display; width: ListView.view.width; text: display; color: display.startsWith("ERROR") ? Theme.bad : display.startsWith("==") ? Theme.text : Theme.dim; font.family: "Consolas, DejaVu Sans Mono, monospace"; font.pixelSize: 12; wrapMode: Text.WrapAnywhere }
                    }
                }
                Item { Layout.fillHeight: true; visible: !logBox.shown }
                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    spacing: 10
                    Btn { visible: logBox.shown; text: "Copy details"; onClicked: Setup.copyLog() }
                    Btn { visible: Setup.running; text: stopping ? "Stopping…" : "Stop"; property bool stopping: false; enabled: !stopping; onClicked: { stopping = true; Setup.cancel() } onVisibleChanged: stopping = false }
                    Btn { visible: !Setup.running; text: "Back to setup"; onClicked: Setup.acknowledge() }
                    Btn { visible: !Setup.running && Game.installed; primary: true; text: "Play"; onClicked: { Setup.acknowledge(); page.done() } }
                }
            }

            // ---- the step ----
            Flickable {
                id: scroll
                visible: !page.busy
                anchors { fill: parent; margins: 34; bottomMargin: 76 }
                contentHeight: body.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: scroll.contentHeight > scroll.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded }
                Loader {
                    id: body
                    width: scroll.width - 16
                    sourceComponent: [general, base, dc, ds, saturn, nds, hd, install][page.step]
                }
            }
            RowLayout {
                visible: !page.busy
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 24 }
                spacing: 10
                Btn { visible: page.step > 0; text: "Back"; onClicked: page.step-- }
                Item { Layout.fillWidth: true }
                Text { visible: page.step > 1 && page.step < page.last; text: "Optional: you can add this at any time"; color: Theme.dim; font.pixelSize: 13 }
                Btn {
                    visible: page.step < page.last
                    primary: true
                    text: page.step > 1 && !page.filled(page.step) ? "Skip" : "Next"
                    enabled: page.step < page.reachable
                    onClicked: page.step++
                }
                Btn { visible: page.step === page.last; primary: true; text: "Install"; enabled: Setup.canInstall; onClicked: Setup.start() }
            }
        }
    }

    component Head: ColumnLayout {
        property string title
        property string text
        Layout.fillWidth: true
        spacing: 6
        Text { text: parent.title; color: Theme.text; font.pixelSize: 26 }
        Text { text: parent.text; visible: text !== ""; color: Theme.dim; font.pixelSize: 15; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    }
    component Installed: Banner { kind: "good" }
    component IconTile: AbstractButton {
        id: tile
        required property var modelData
        readonly property bool on: modelData.id === Setup.icon
        width: 172; height: 150
        checkable: false
        onClicked: Setup.icon = modelData.id
        Accessible.role: Accessible.RadioButton
        Accessible.name: modelData.title + ", " + modelData.note
        Accessible.checked: on
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: Rectangle {
            radius: 12
            color: tile.on ? Theme.redDeep : tile.hovered ? Theme.raised : Theme.field
            border.width: tile.visualFocus ? 2 : 0; border.color: "white"
        }
        contentItem: Item {
            Image {
                anchors { top: parent.top; topMargin: 6; horizontalCenter: parent.horizontalCenter }
                width: 64; height: 64
                source: tile.modelData.picture
                // The old icons are 16 or 32 pixels wide and meant to look it.
                smooth: sourceSize.width > 64; mipmap: smooth
                fillMode: Image.PreserveAspectFit
            }
            Text { y: 78; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: tile.modelData.title; color: Theme.text; font.pixelSize: 14; elide: Text.ElideRight }
            Text { y: 98; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: tile.modelData.note; color: tile.on ? "white" : Theme.dim; font.pixelSize: 11; wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight }
        }
    }

    Component {
        id: general
        ColumnLayout {
            spacing: 22
            Head { title: "General"; text: "Where the game goes, and how its files are stored." }
            ColumnLayout {
                Layout.fillWidth: true; spacing: 6
                Text { text: "Installation folder"; color: Theme.text; font.pixelSize: 16 }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    TextField {
                        id: dir
                        Layout.fillWidth: true; text: Setup.installDir; color: Theme.text; font.pixelSize: 14; selectByMouse: true
                        leftPadding: 14; topPadding: 9; bottomPadding: 9
                        onEditingFinished: Setup.installDir = text
                        background: Rectangle { radius: 8; color: Theme.field; border.color: dir.activeFocus ? "white" : "#5a5a5a" }
                    }
                    Btn { text: "Browse…"; onClicked: dirDialog.open() }
                }
                Text { visible: text !== ""; text: Setup.installDirProblem; color: Theme.bad; font.pixelSize: 14; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                FolderDialog { id: dirDialog; onAccepted: Setup.installDir = selectedFolder }
            }
            ColumnLayout {
                Layout.fillWidth: true; spacing: 6
                Text { text: "ffmpeg"; color: Theme.text; font.pixelSize: 16 }
                Text { text: "Converts the movies, sounds and pictures."; color: Theme.dim; font.pixelSize: 13 }
                Text { visible: Setup.ffmpegFound !== ""; text: "✓  " + Setup.ffmpegFound; color: Theme.good; font.pixelSize: 14; Layout.fillWidth: true; elide: Text.ElideMiddle }
                Banner { kind: "warn"; text: Setup.ffmpegFound === "" ? Setup.ffmpegProblem + "." : "" }
                RowLayout {
                    spacing: 14
                    Btn { text: "Choose ffmpeg…"; onClicked: ffDialog.open() }
                    Check { Layout.preferredWidth: 420; text: "Download it for me"; note: "About 120 MB, kept in the launcher's own folder"; checked: Setup.ffmpegDownload; onClicked: Setup.ffmpegDownload = checked }
                }
                FileDialog { id: ffDialog; nameFilters: Qt.platform.os === "windows" ? ["ffmpeg (ffmpeg.exe)"] : ["All files (*)"]; onAccepted: Setup.ffmpegPath = selectedFile }
            }
            Setting { title: "Pictures"; note: "WebP takes less space and loses nothing. Textures the game recolours by palette always keep their original format."
                Choice { options: [{ id: true, name: "WebP" }, { id: false, name: "Original" }]; value: Setup.webp; onPicked: id => Setup.webp = id } }
            Setting { title: "Sounds"; note: "Ogg Vorbis at high quality is about a fifth of the size of WAV."
                Choice { options: [{ id: true, name: "OGG" }, { id: false, name: "WAV" }]; value: Setup.ogg; onPicked: id => Setup.ogg = id } }
            Check { text: Game.hasBuild ? "Update the game to the latest build" : "Download the latest build of the game"; checked: Setup.updateGame; enabled: Game.hasBuild && !Setup.localBuild.ok; onClicked: Setup.updateGame = checked }
            SourcePicker { source: Setup.localBuild; label: "Use my own build instead (advanced)"; hint: "residentevil executable"; filters: Qt.platform.os === "windows" ? ["Game (*.exe)"] : ["All files (*)"] }
        }
    }
    Component {
        id: base
        ColumnLayout {
            spacing: 20
            Head { title: "Base game"; text: "The PC release the game runs on: the folder of the GOG or Steam version, or the original disc from any region. Its movies are converted to MP4." }
            Installed { text: Game.hasBase ? "Already installed. Choose a source only to import it again or to add another region's files." : "" }
            SourcePicker { source: Setup.base; label: "PC release"; hint: "Game folder or disc image"; folders: true }
        }
    }
    Component {
        id: dc
        ColumnLayout {
            spacing: 18
            Head { title: "Director's Cut"; text: "Adds the Director's Cut as a game mode: the arrange game with its rooms, camera angles, enemies and outfits. Takes the original PlayStation disc or the Dual Shock version, from any region." }
            Installed { text: Game.feature("dc") ? "The Director's Cut is installed." : "" }
            SourcePicker { source: Setup.dc; label: "PlayStation disc image"; hint: ".chd, .cue or .bin" }
            Banner { kind: "warn"; text: Setup.dc.dualShock ? "This is the Dual Shock version. Its soundtrack is a different one, so the high-quality versions of the original music cannot be imported from it. Use an original Director's Cut disc for those." : "" }
            Check { enabled: Setup.dc.ok; checked: Setup.dcAudio; onClicked: Setup.dcAudio = checked
                text: Setup.dc.dualShock ? "Replace the PC's sounds and voices with this disc's" : "Replace the PC's sounds, voices and music with this disc's"
                note: "44.1 kHz stereo instead of the PC release's 22 kHz. Applies to every game mode." }
            Check { enabled: Setup.dc.ok; checked: Setup.dcMovies; onClicked: Setup.dcMovies = checked
                text: "Replace the PC's movies with this disc's"; note: "Takes a few minutes. Applies to every game mode." }
        }
    }
    Component {
        id: ds
        ColumnLayout {
            spacing: 18
            Head { title: "Dual Shock version"; text: "What the Director's Cut - Dual Shock Ver. added. It works in every game mode." }
            Installed { text: Game.feature("dsmusic") || Game.feature("vibration") ? "Dual Shock features are installed." : "" }
            Check { visible: Setup.dc.dualShock; checked: Setup.dsEnabled; onClicked: Setup.dsEnabled = checked
                text: "Use the disc from the previous step"; note: Setup.dc.title }
            SourcePicker { visible: !Setup.dc.dualShock; source: Setup.ds; label: "Dual Shock Ver. disc image"; hint: ".chd, .cue or .bin" }
            ColumnLayout {
                enabled: Setup.ds.ok || (Setup.dc.dualShock && Setup.dsEnabled)
                Layout.fillWidth: true; spacing: 10
                Check { enabled: parent.enabled; checked: Setup.dsMusic; onClicked: Setup.dsMusic = checked; text: "Soundtrack"; note: "Choose it under Settings > Audio" }
                Check { enabled: parent.enabled; checked: Setup.dsVibration; onClicked: Setup.dsVibration = checked; text: "Vibration in room events"; note: "Adds the disc's vibration commands to the rooms of the original game and the Director's Cut" }
                Check { enabled: parent.enabled; checked: Setup.dsMovies; onClicked: Setup.dsMovies = checked; text: "Movies with the new score"; note: "Kept beside the originals. Takes a few minutes." }
                Check { enabled: parent.enabled; checked: Setup.dsWarning; onClicked: Setup.dsWarning = checked; text: "Content warning screen"; note: "Shown before the logos" }
            }
        }
    }
    Component {
        id: saturn
        ColumnLayout {
            spacing: 18
            Head { title: "Sega Saturn"; text: "Adds the Saturn version as a game mode, and the Battle Game: the Tick, Zombie Wesker, the Saturn's outfits, its arenas and laboratory. Takes the USA, European or Japanese disc; the Japanese one also has the rotating BIO HAZARD logo on the results screen." }
            Installed { text: Game.feature("saturn") ? "The Saturn version is installed. A disc of another region adds its language." : "" }
            SourcePicker { source: Setup.saturn; label: "Saturn disc image"; hint: ".chd, .cue, .bin or .iso" }
            Check { enabled: Setup.saturn.ok; checked: Setup.saturnMusic; onClicked: Setup.saturnMusic = checked; text: "Soundtrack"; note: "The Saturn's arrangement of the music, for every game mode. Choose it under Settings > Audio." }
        }
    }
    Component {
        id: nds
        ColumnLayout {
            spacing: 18
            Head { title: "Deadly Silence"; text: "Importing the Nintendo DS version is not supported yet." }
            Banner { text: "Coming soon" }
        }
    }
    Component {
        id: hd
        ColumnLayout {
            spacing: 18
            property bool folders: Setup.hdHires.path !== "" || Setup.hdMovie.path !== "" || Setup.hdDc.path !== ""
            id: hdc
            Head { title: "HD packs"; text: "High-resolution backgrounds, characters, menus and movies from a Classic REbirth pack, such as the Seamless HD Project." }
            Installed { text: Game.feature("hd") ? "An HD pack is installed." : "" }
            Choice { options: [{ id: false, name: "Zip file" }, { id: true, name: "Unpacked folders" }]; value: hdc.folders; onPicked: id => { hdc.folders = id; if (id) Setup.hdZip.clear(); else { Setup.hdHires.clear(); Setup.hdMovie.clear(); Setup.hdDc.clear() } } }
            SourcePicker { visible: !hdc.folders; source: Setup.hdZip; label: "Pack"; hint: ".zip holding hires, movie or bio1dc"; filters: ["Zip archives (*.zip)"] }
            SourcePicker { visible: hdc.folders; source: Setup.hdHires; label: "hires"; hint: "Pictures for the original game"; files: false; folders: true }
            SourcePicker { visible: hdc.folders; source: Setup.hdMovie; label: "movie"; hint: "Movies"; files: false; folders: true }
            SourcePicker { visible: hdc.folders; source: Setup.hdDc; label: "bio1dc"; hint: "Pictures for the Director's Cut"; files: false; folders: true }
            Banner { kind: "warn"; text: Setup.hdDc.ok && !Setup.dc.ok && !Game.feature("dc") ? "The Director's Cut is not installed, so its pictures will be skipped." : "" }
            Setting { title: "Capcom logo movie"; note: "When the pack has more than one cut"
                Choice { options: [{ id: 0, name: "Pack's own" }, { id: 1, name: "Cubes" }, { id: 2, name: "Original" }]; value: Setup.hdCapcom; onPicked: id => Setup.hdCapcom = id } }
            Setting { title: "Shark movie"; note: "When the pack has more than one cut"
                Choice { options: [{ id: 0, name: "Pack's own" }, { id: 1, name: "With Jill" }, { id: 2, name: "Original" }]; value: Setup.hdDm7; onPicked: id => Setup.hdDm7 = id } }
        }
    }
    Component {
        id: install
        ColumnLayout {
            spacing: 14
            Head { title: "Ready to install"; text: "Nothing has been changed so far. Check the list and start." }
            ColumnLayout {
                visible: Setup.icons.length > 0
                Layout.fillWidth: true; Layout.bottomMargin: 8
                spacing: 8
                Text { text: "Game icon"; color: Theme.text; font.pixelSize: 16; font.bold: true }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.dim; font.pixelSize: 14; text: "For the game's window and taskbar button. These were found in the releases you chose." }
                Flow {
                    Layout.fillWidth: true
                    spacing: 10
                    Repeater { model: Setup.icons; IconTile { } }
                }
            }
            Repeater {
                model: Setup.summary
                RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 20
                    Text { Layout.preferredWidth: 170; Layout.alignment: Qt.AlignTop; text: modelData.title; color: Theme.text; font.pixelSize: 16; font.bold: true }
                    Text { Layout.fillWidth: true; text: modelData.lines.join("\n"); color: Theme.dim; font.pixelSize: 15; wrapMode: Text.WordWrap }
                }
            }
            Banner { kind: "warn"; text: Game.running ? "Close the game before installing." : "" }
            Banner { kind: "warn"; text: !Setup.canInstall && !Game.running && Setup.summary.length < 2 ? "There is nothing to install yet: pick a source in one of the steps." : "" }
        }
    }
}
