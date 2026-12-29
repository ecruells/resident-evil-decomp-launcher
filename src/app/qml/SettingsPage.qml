import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Launcher

Item {
    id: page
    property int section: 0
    signal setup(int step)
    signal outfits()
    readonly property var sections: ["Display", "Input", "Audio", "Game", "Bonus", "Language", "Features", "Launcher"]
    onVisibleChanged: if (visible) Game.refresh()
    Binding { target: Controllers; property: "active"; value: page.visible && page.section === 1 }

    ColumnLayout {
        anchors { fill: parent; leftMargin: 44; rightMargin: 44; topMargin: 14; bottomMargin: 26 }
        spacing: 12
        Text { Layout.alignment: Qt.AlignHCenter; text: "Settings"; font.family: Theme.title; font.pixelSize: 72; color: Theme.text }
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            radius: 28; color: Theme.panel
            RowLayout {
                anchors { fill: parent; margins: 30 }
                spacing: 28
                ColumnLayout {
                    Layout.preferredWidth: 170; Layout.maximumWidth: 170; Layout.fillWidth: false; Layout.fillHeight: true
                    spacing: 2
                    Repeater {
                        model: page.sections
                        AbstractButton {
                            id: item
                            required property int index
                            required property string modelData
                            Layout.fillWidth: true
                            implicitHeight: 44
                            onClicked: { page.section = index; scroll.contentY = 0 }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            contentItem: Text { leftPadding: 12; verticalAlignment: Text.AlignVCenter; text: item.modelData; font.pixelSize: 23; color: page.section === item.index || item.hovered || item.visualFocus ? Theme.text : Theme.dim }
                            background: Rectangle { color: "transparent"; Rectangle { visible: page.section === item.index; width: 3; height: 26; radius: 2; anchors.verticalCenter: parent.verticalCenter; color: Theme.red } }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
                Rectangle { Layout.preferredWidth: 2; Layout.fillHeight: true; color: "#e0e0e0" }
                Flickable {
                    id: scroll
                    Layout.fillWidth: true; Layout.fillHeight: true
                    contentHeight: body.implicitHeight
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar { }
                    ColumnLayout {
                        id: body
                        width: scroll.width - 18
                        spacing: 14
                        Banner { kind: "warn"; text: Game.running && page.section < 5 ? "The game is running and saves its own settings when it closes; changes made now may be lost." : "" }
                        Banner { text: !Game.hasBuild && page.section < 6 ? "The game is not installed yet." : ""; action: "Setup"; onActed: page.setup(0) }
                        Loader {
                            Layout.fillWidth: true
                            active: Game.hasBuild || page.section >= 6
                            sourceComponent: [display, input, audio, game, bonus, language, features, launcher][page.section]
                        }
                    }
                }
            }
        }
    }

    function missing(id) { const f = Game.features.find(x => x.id === id); return f && !f.installed ? f.needs + "." : "" }

    Component { id: display
        ColumnLayout {
            Setting { title: "Fullscreen"; OnOff { section: "Display"; key: "FullScreen" } }
            Setting {
                title: "Resolution"
                Combo {
                    id: res
                    readonly property string now: Game.setting("Display", "Width", "640") + " × " + Game.setting("Display", "Height", "480")
                    model: Game.resolutions
                    textRole: "name"
                    displayText: now
                    onActivated: i => { Game.setSetting("Display", "Width", model[i].w); Game.setSetting("Display", "Height", model[i].h); displayText = model[i].name }
                }
            }
            Setting { title: "Wait for vertical sync"; note: "Removes tearing; the game keeps its own pace either way"; OnOff { section: "Display"; key: "VSync" } }
            Setting { title: "HD pictures and movies"; note: "Also draws text in high resolution"; missing: page.missing("hd"); OnOff { section: "Textures"; key: "HdTextures"; fallback: "1" } }
        }
    }
    Component { id: input
        ColumnLayout {
            Setting { title: "Analog stick"; note: "Classic: any direction past a third of the way. Dual Shock: that version's own thresholds."
                Choice { options: [{ id: "CLASSIC", name: "Classic" }, { id: "DUALSHOCK", name: "Dual Shock" }, { id: "OFF", name: "Off" }]; value: Game.setting("Input", "AnalogStick", "CLASSIC"); onPicked: id => { value = id; Game.setSetting("Input", "AnalogStick", id) } } }
            Setting { title: "Vibration"; missing: page.missing("vibration"); OnOff { section: "Input"; key: "Vibration" } }
            Text { text: "Controller"; color: Theme.text; font.pixelSize: 20; Layout.topMargin: 6 }
            Banner { kind: "warn"; text: Game.hasBuild && !Game.readsControllers ? "The installed game is older than these settings and keeps its own controller buttons. Update it in Settings > Launcher." : "" }
            Setting { title: "Buttons of"; note: Controllers.connected !== "" ? "Connected: " + Controllers.connected : "No controller connected"
                Combo { model: Controllers.types; textRole: "name"; displayText: model[Controllers.type].name; currentIndex: Controllers.type; onActivated: i => Controllers.type = i } }
            ButtonGrid { examine: false }
            Text { text: "While examining an item"; color: Theme.dim; font.pixelSize: 15; Layout.topMargin: 4 }
            ButtonGrid { examine: true }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.dim; font.pixelSize: 13; text: "Open a list and choose, or press the button on the controller. The d-pad and the left stick always move." }
            Btn { text: "Reset this controller"; onClicked: Controllers.reset() }
            Rectangle { Layout.fillWidth: true; Layout.topMargin: 26; height: 1; color: "#444444" }
            Text { text: "Keyboard"; color: Theme.text; font.pixelSize: 20; Layout.topMargin: 14 }
            Banner { text: Game.canRebindKeys ? "" : "Change the keys in the game: Options > Input > Keyboard." }
            Item {
                id: keys
                visible: Game.canRebindKeys
                Layout.fillWidth: true
                implicitHeight: grid.implicitHeight
                property int waiting: -1
                property string note: ""
                property var bindings: Game.keyBindings()
                Connections { target: Game; function onChanged() { keys.bindings = Game.keyBindings() } }
                Keys.onPressed: e => {
                    if (waiting < 0) return
                    e.accepted = true
                    if (e.key === Qt.Key_Escape) { waiting = -1; return }
                    if (Game.bindKey(waiting, e.nativeVirtualKey)) { note = ""; waiting = -1 }
                    else note = "The game cannot use that key."
                }
                onActiveFocusChanged: if (!activeFocus) waiting = -1
                ColumnLayout {
                    id: grid
                    width: parent.width
                    spacing: 14
                    Repeater {
                        model: [false, true]
                        ColumnLayout {
                            id: some
                            required property bool modelData
                            Layout.fillWidth: true
                            spacing: 14
                            Text { visible: some.modelData; text: "While examining an item"; color: Theme.dim; font.pixelSize: 15; Layout.topMargin: 4 }
                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2; columnSpacing: 24; rowSpacing: 8
                                Repeater {
                                    model: keys.bindings.map((b, i) => ({ label: b.label, keys: b.keys, examine: b.examine, n: i })).filter(b => b.examine === some.modelData)
                                    RowLayout {
                                        required property var modelData
                                        Layout.fillWidth: true; Layout.preferredWidth: 1
                                        Text { Layout.fillWidth: true; text: modelData.label; color: Theme.text; font.pixelSize: 15 }
                                        Btn { Layout.preferredWidth: 170; primary: keys.waiting === modelData.n; text: keys.waiting === modelData.n ? "Press a key…" : modelData.keys || "–"; onClicked: { keys.note = ""; keys.forceActiveFocus(); keys.waiting = modelData.n } }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            Text { text: keys.note; visible: text !== ""; color: Theme.bad; font.pixelSize: 14 }
            Btn { visible: Game.canRebindKeys; text: "Reset the keyboard"; onClicked: Game.resetKeys() }
        }
    }
    component ButtonGrid: GridLayout {
        id: pad
        property bool examine
        Layout.fillWidth: true
        columns: 2; columnSpacing: 24; rowSpacing: 8
        Repeater {
            // By number, so an open list survives the others changing.
            model: Controllers.bindings.filter(b => b.examine === pad.examine).length
            RowLayout {
                id: line
                required property int index
                readonly property var b: Controllers.bindings.filter(b => b.examine === pad.examine)[index]
                Layout.fillWidth: true; Layout.preferredWidth: 1
                Text { Layout.fillWidth: true; text: line.b.label; color: Theme.text; font.pixelSize: 15 }
                Combo {
                    id: list
                    implicitWidth: 170
                    model: Controllers.buttons
                    textRole: "name"
                    displayText: popup.visible ? "Press or choose…" : line.b.text
                    currentIndex: -1
                    onActivated: i => Controllers.bind(line.b.function, model[i].id)
                    Connections { target: list.popup; function onVisibleChanged() { Controllers.listening = list.popup.visible } }
                    Connections { target: Controllers; enabled: list.popup.visible; function onPressed(button) { list.popup.close(); Controllers.bind(line.b.function, button) } }
                }
            }
        }
    }
    component Volume: RowLayout {
        id: v
        property string key
        spacing: 12
        Slider {
            id: sl
            implicitWidth: 240
            from: 0; to: 10; stepSize: 1; snapMode: Slider.SnapAlways
            value: parseInt(Game.setting("Sound", v.key, "10"))
            onPressedChanged: if (!pressed) Game.setSetting("Sound", v.key, Math.round(value).toString())
            Keys.onReleased: Game.setSetting("Sound", v.key, Math.round(value).toString())
            background: Rectangle { x: sl.leftPadding; y: sl.height / 2 - 3; width: sl.availableWidth; height: 6; radius: 3; color: Theme.field; Rectangle { width: sl.visualPosition * parent.width; height: 6; radius: 3; color: Theme.redDeep } }
            handle: Rectangle { x: sl.leftPadding + sl.visualPosition * (sl.availableWidth - width); y: sl.height / 2 - height / 2; width: 20; height: 20; radius: 10; color: "white"; border.width: sl.visualFocus ? 3 : 0; border.color: Theme.red }
        }
        Text { text: Math.round(sl.value); color: Theme.text; font.pixelSize: 16; Layout.preferredWidth: 24 }
    }
    Component { id: audio
        ColumnLayout {
            Setting { title: "Output"; Choice { options: [{ id: "0", name: "Stereo" }, { id: "1", name: "Mono" }]; value: Game.setting("Sound", "Mono", "0"); onPicked: id => { value = id; Game.setSetting("Sound", "Mono", id) } } }
            Setting { title: "Music volume"; Volume { key: "BgmVolume" } }
            Setting { title: "Effects and voices volume"; Volume { key: "SeVolume" } }
            Setting { title: "Soundtrack"; note: "Used in every game mode"
                missing: Game.soundtracks.length > 1 ? "" : "Only the original is installed. The Dual Shock and Saturn discs have their own."
                Choice { options: Game.soundtracks; value: Game.setting("Sound", "Soundtrack", "ORIGINAL"); onPicked: id => { value = id; Game.setSetting("Sound", "Soundtrack", id) } } }
            Setting { title: "Dual Shock movies"; note: "The same movies with that version's score"; missing: page.missing("dsmovies"); OnOff { section: "Sound"; key: "DualShockMovies" } }
        }
    }
    Component { id: game
        ColumnLayout {
            Setting { title: "Western difficulty"; note: "The rules of the American and European console versions: tougher enemies, no auto-aim, two ink ribbons at a time. For the original game and the Director's Cut, except its Training; the western Saturn version always uses them."; OnOff { section: "Game"; key: "WesternDifficulty" } }
            Setting { title: "Offer the Battle Game from the start"; note: "Otherwise it appears after finishing the game once"; missing: page.missing("saturn"); OnOff { section: "Game"; key: "BattleGame" } }
            Setting { title: "Skip every movie"; note: "Also the endings and staff rolls, which the original does not let you skip"; OnOff { section: "Game"; key: "SkipUnskippableFmv" } }
            Setting { title: "PlayStation staff roll"; note: "Draws the PlayStation version's credits over the ending"; missing: page.missing("credits"); OnOff { section: "Game"; key: "Ps1EndingCredits" } }
        }
    }
    Component { id: bonus
        ColumnLayout {
            readonly property var b: Game.bonus
            Banner { text: b.exists ? "" : "Finish the game to unlock outfits and weapons. What you earn is kept for every game mode." }
            Setting { title: "Outfits"; note: "What each character wears, with your own models too"; Btn { text: "Open"; onClicked: page.outfits() } }
            Repeater {
                model: b.weapons
                Setting {
                    id: gun
                    required property var modelData
                    required property int index
                    title: modelData.name
                    note: modelData.unlocked ? "In the item box of a new game" : "Locked"
                    Choice { enabled: gun.modelData.unlocked; options: [{ id: false, name: "Off" }, { id: true, name: "On" }]; value: gun.modelData.unlocked && gun.modelData.on; onPicked: id => Game.setBonusWeapon(gun.index, id) }
                }
            }
        }
    }
    Component { id: language
        ColumnLayout {
            spacing: 18
            Setting { title: "Language"; note: "Text, menus and documents. Voices are in English in every release."
                Choice { options: Game.languages; value: Game.language; onPicked: id => Game.language = id } }
            Text { text: "Add a language"; color: Theme.text; font.pixelSize: 20 }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.dim; font.pixelSize: 14; text: "Any release of the game brings its own language: the French, German and Japanese PlayStation discs, the Japanese Saturn disc, or a PC release. Only the language is taken from it." }
            Banner { text: Game.hasBase ? "" : "Install the base game first."; action: "Setup"; onActed: page.setup(1) }
            SourcePicker { visible: Game.hasBase; source: Setup.language; hint: "Disc image or game folder"; folders: true }
            Btn { visible: Game.hasBase; primary: true; text: "Add language"; enabled: Setup.language.ok && !Setup.running && Setup.ffmpegFound !== ""; onClicked: { Setup.addLanguage(); page.setup(7) } }
            Banner { kind: "warn"; text: Setup.ffmpegFound === "" ? "ffmpeg is needed for this. Choose or download it in Setup > General." : "" }
        }
    }
    Component { id: features
        ColumnLayout {
            spacing: 4
            Text { Layout.fillWidth: true; Layout.bottomMargin: 10; wrapMode: Text.WordWrap; color: Theme.dim; font.pixelSize: 15; text: "What each part of the game needs, and whether it is there." }
            Repeater {
                model: Game.features
                RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(46, lines.implicitHeight + 12)
                    spacing: 14
                    Rectangle { Layout.preferredWidth: 24; Layout.preferredHeight: 24; radius: 12; color: "transparent"; border.color: modelData.installed ? Theme.good : Theme.warn
                        Text { anchors.centerIn: parent; text: modelData.installed ? "✓" : "!"; color: parent.border.color; font.pixelSize: 14; font.bold: true } }
                    ColumnLayout {
                        id: lines
                        Layout.fillWidth: true; spacing: 1
                        Text { text: modelData.title; color: Theme.text; font.pixelSize: 16; Layout.fillWidth: true; elide: Text.ElideRight }
                        Text { visible: !modelData.installed; text: modelData.needs; color: Theme.dim; font.pixelSize: 13; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    }
                    Btn { visible: !modelData.installed; text: "Add"; onClicked: modelData.step === 7 ? page.section = 5 : page.setup(modelData.step) }
                }
            }
        }
    }
    Component { id: launcher
        ColumnLayout {
            Setting { title: "Launcher " + Updater.version; note: Updater.busy ? "Working…" : Updater.message
                Row { spacing: 8
                    Btn { text: "Check for updates"; enabled: !Updater.busy; onClicked: Updater.check(false) }
                    Btn { visible: Updater.available; primary: true; text: "Update"; enabled: !Updater.busy; onClicked: Updater.install() } } }
            Setting { title: "Game " + (Game.hasBuild ? Game.version : "(not installed)"); note: Updater.gameAvailable ? "Version " + Updater.gameLatest + " is available" : ""
                Btn { visible: Game.hasBuild; text: Updater.gameAvailable ? "Update game" : "Reinstall"; enabled: !Setup.running && !Game.running; onClicked: { Setup.updateBuild(); page.setup(7) } } }
            Setting { title: "Game folder"; note: Game.installDir
                Btn { text: "Open"; enabled: Game.hasBuild; onClicked: Game.openFolder() } }
            Text { visible: Updater.portable; text: "Portable copy: everything is kept beside the launcher."; color: Theme.dim; font.pixelSize: 13 }
        }
    }
}
