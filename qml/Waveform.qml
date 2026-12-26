// Waveform: recording level as bars. Moves only when `level` changes (the voice provider pushes it while the
// hotkey is held), so nothing animates once recording stops or the item is hidden.
//   Waveform { level: card.level; active: card.active; bars: 9; maxHeight: 18 }
import QtQuick
import HxUi

Row {
    id: root
    property real level: 0
    property bool active: true
    property int bars: 9
    property int barWidth: 3
    property int maxHeight: 18
    property color color: Theme.brand
    property int phase: 0
    spacing: 3
    height: maxHeight
    onLevelChanged: phase = (phase + 1) % 3

    Repeater {
        model: root.bars
        Rectangle {
            required property int index
            readonly property real shape: 1 - Math.abs(index - (root.bars - 1) / 2) / root.bars
            readonly property real jitter: 0.7 + 0.15 * ((index + root.phase) % 3)
            readonly property real amount: root.active ? Math.min(1, root.level * shape * jitter * 1.4) : 0
            anchors.verticalCenter: parent.verticalCenter
            width: root.barWidth
            height: Math.max(root.barWidth, root.maxHeight * amount)
            radius: width / 2
            color: root.color
            opacity: root.active ? 1 : 0.4
            Behavior on height { NumberAnimation { duration: Theme.reducedMotion ? 0 : 80; easing.type: Easing.OutQuad } }
        }
    }
}
