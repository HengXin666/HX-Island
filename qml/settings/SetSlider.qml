// SetSlider: egui's Slider in the settings: a thin rounded rail, a round handle (r 10, button fill with a light ring)
// and, when `suffix` is set, the value in a 56 wide field after it (大小 80–140 %).
//   SetSlider { from: 80; to: 140; step: 5; value: 100; suffix: "%"; onMoved: v => ... }
import QtQuick

Row {
    id: sl
    property real from: 0
    property real to: 100
    property real step: 1
    property real value: 0
    property string suffix: ""
    property real railWidth: 180
    signal moved(real value)
    spacing: 8
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
    Item {
        id: rail
        width: sl.railWidth; height: 28
        anchors.verticalCenter: parent.verticalCenter
        readonly property real k: (sl.value - sl.from) / Math.max(1e-6, sl.to - sl.from)
        Rectangle { x: 0; y: 11; width: parent.width; height: 6; radius: 3; color: SetPal.button }
        Rectangle {
            x: 10 + rail.k * (rail.width - 20) - 10; y: 4; width: 20; height: 20; radius: 10
            color: SetPal.button; border.width: 1.5; border.color: SetPal.c("#c8c8c8", "#8c8c8c")
        }
        function at(px) {
            const k = Math.max(0, Math.min(1, (px - 10) / (rail.width - 20)))
            const v = Math.round((sl.from + k * (sl.to - sl.from)) / sl.step) * sl.step
            if (v !== sl.value) sl.moved(v)
        }
        DragHandler { target: null; xAxis.enabled: true; yAxis.enabled: false; onCentroidChanged: if (active) rail.at(centroid.position.x) }
        TapHandler { onTapped: p => rail.at(p.position.x) }
    }
    Rectangle {
        visible: sl.suffix !== ""
        width: 56; height: 28; radius: 7
        anchors.verticalCenter: parent.verticalCenter
        color: SetPal.button
        SetText { anchors.centerIn: parent; px: 12.5; text: Math.round(sl.value) + sl.suffix }
    }
}
