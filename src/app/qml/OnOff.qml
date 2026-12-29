import QtQuick
import Launcher

// A config.ini key that is 0 or 1.
Choice {
    property string section
    property string key
    property string fallback: "0"
    options: [{ id: "0", name: "Off" }, { id: "1", name: "On" }]
    Component.onCompleted: value = Game.setting(section, key, fallback) === "0" ? "0" : "1"
    onPicked: id => Game.setSetting(section, key, id)
    Connections { target: Game; function onChanged() { value = Game.setting(section, key, fallback) === "0" ? "0" : "1" } }
}
