// SetSegmented: 岛仔's segmented picker: frame rgb(28,28,30) radius 8 padding 3; items 26 tall, at least itemWidth
// (text + 20), 2 apart (egui's 28 px interact height: the frame is 34); the selected one rgb(72,72,76) radius 6 with a shadow; 12 px labels
// (daozai src/extras.rs:1658 settings_segmented).
//   SetSegmented { options: [{ value: "system", label: "跟随系统" }, ...]; value: cur; itemWidth: 74; onPicked: v => ... }
pragma ComponentBehavior: Bound
import QtQuick

Rectangle {
    id: seg
    property var options: []
    property var value
    property real itemWidth: 62
    // wraps after this many items (egui horizontal_wrapped in a narrow card); 0 = one line
    property int columns: 0
    signal picked(var value)
    // keyboard: Tab focuses the picker, ←/→ pick the neighbour; a screen reader sees a group of radio buttons
    readonly property int curIndex: options.findIndex(o => o.value === value)
    function step(d) {
        const i = Math.max(0, Math.min(options.length - 1, curIndex + d))
        if (enabled && i !== curIndex && options[i]) picked(options[i].value)
    }
    activeFocusOnTab: enabled && options.length > 1
    Accessible.role: Accessible.Grouping
    Accessible.name: options[curIndex] ? options[curIndex].label : ""
    Keys.onLeftPressed: step(-1)
    Keys.onRightPressed: step(1)
    border.width: activeFocus ? 2 : 0
    border.color: SetPal.accent
    implicitWidth: flow.implicitWidth + 6
    implicitHeight: flow.implicitHeight + 6
    radius: 8
    color: SetPal.segBg
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
    Grid {
        id: flow
        x: 3; y: 3
        spacing: 2
        columns: seg.columns > 0 ? seg.columns : Math.max(1, seg.options.length)
        Repeater {
            model: seg.options
            Item {
                id: it
                required property var modelData
                readonly property bool selected: seg.value === modelData.value
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.label
                Accessible.checkable: true
                Accessible.checked: selected
                Accessible.onPressAction: if (seg.enabled && !selected) seg.picked(modelData.value)
                width: Math.max(seg.itemWidth, lbl.implicitWidth + 20)
                height: 28
                Rectangle { // shadow (offset 0,1 blur 4)
                    visible: it.selected
                    anchors.fill: parent; anchors.topMargin: 1; anchors.bottomMargin: -1
                    radius: 6; color: Qt.rgba(0, 0, 0, SetPal.dark ? 90 / 255 : 38 / 255)
                }
                Rectangle { anchors.fill: parent; radius: 6; color: it.selected ? SetPal.segSelected : hov.hovered ? Qt.rgba(1, 1, 1, SetPal.dark ? 0.04 : 0) : "transparent" }
                SetText { id: lbl; anchors.centerIn: parent; px: 12; text: it.modelData.label; color: it.selected ? SetPal.text : SetPal.segText }
                HoverHandler { id: hov; cursorShape: Qt.PointingHandCursor }
                TapHandler { enabled: seg.enabled; onTapped: if (!it.selected) seg.picked(it.modelData.value) }
            }
        }
    }
}
