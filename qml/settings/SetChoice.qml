// SetChoice: a SegmentedControl over config values: `values` are what is written, `model` the labels; `value` the
// key's current value. picked(v) when the user chooses one.
//   SetChoice { model: ["刘海", "胶囊"]; values: ["notch", "capsule"]; value: s.val("appearance.shape", "notch"); onPicked: v => s.put(...) }
import QtQuick
import HxUi

SegmentedControl {
    id: root
    property var values: []
    property var value
    signal picked(var v)
    size: "sm"
    currentIndex: Math.max(0, values.indexOf(value))
    onActivated: i => root.picked(root.values[i])
}
