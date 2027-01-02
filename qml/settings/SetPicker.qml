// SetPicker: a button showing the chosen option that opens a Menu of all of them, for a choice with too many options
// for a segmented control. options: [{ value, text }]; picked(v).
//   SetPicker { options: [{ value: "ring", text: "圆环频谱" }, ...]; value: s.val("music.ambient.style", "ring"); onPicked: v => ... }
pragma ComponentBehavior: Bound
import QtQuick
import HxUi

Button {
    id: root
    property var options: []
    property var value
    signal picked(var v)
    size: "sm"
    readonly property var chosen: options.find(o => o.value === value) || options[0] || ({ text: "" })
    text: chosen.text + "  ▾"
    Accessible.description: "当前：" + chosen.text
    onClicked: menu.popup(root, 0, root.height + 4)
    Menu {
        id: menu
        model: root.options.map(o => ({ id: String(o.value), text: o.text, checkable: true, checked: o.value === root.value }))
        onTriggered: id => { const o = root.options.find(x => String(x.value) === id); if (o) root.picked(o.value) }
    }
}
