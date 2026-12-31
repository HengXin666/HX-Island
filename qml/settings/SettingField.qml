// SettingField: a TextField bound to one config key, written when editing finishes (Enter or leaving the field).
// number: an integer key (empty restores the default); otherwise a string key.
//   SettingField { controller: c; path: "providers.aiquota.alert_pct"; number: true }
import QtQuick
import HxUi

TextField {
    id: root
    required property QtObject controller
    required property string path
    property bool number: false
    function read() { root.controller.revision; const v = root.controller.value(root.path); return v === undefined || v === null ? "" : String(v) }
    text: read()
    implicitWidth: number ? 96 : 300
    inputMethodHints: number ? Qt.ImhDigitsOnly : Qt.ImhNone
    validator: number ? intOnly : null
    IntValidator { id: intOnly; bottom: 0; top: 100000 }
    onEditingFinished: {
        const t = text.trim()
        if (t === read())
            return
        root.controller.setValue(root.path, number ? (t === "" ? null : parseInt(t)) : t)
        text = Qt.binding(read)
    }
}
