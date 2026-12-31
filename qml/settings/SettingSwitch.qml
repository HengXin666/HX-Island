// SettingSwitch: a ToggleSwitch bound to one config key: shows the effective value and writes the key when flipped
// (the binding comes back after the write, so the switch always shows what the file says).
//   SettingSwitch { controller: c; path: "general.hover_switch" }
import QtQuick
import HxUi

ToggleSwitch {
    id: root
    required property QtObject controller
    required property string path
    function read() { root.controller.revision; return !!root.controller.value(root.path) }
    checked: read()
    onToggled: {
        root.controller.setValue(root.path, checked)
        checked = Qt.binding(read)
    }
}
