// SetCombo: egui's ComboBox in the settings: a button-coloured box (radius 7, 28 tall) with the choice and a ▼ at
// the right; a list drops under it.
//   SetCombo { width: 210; options: [{ value: "", label: "跟随系统" }]; value: cur; onPicked: v => ... }
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as C

Rectangle {
    id: cb
    property var options: []
    property var value
    signal picked(var value)
    implicitWidth: 210
    implicitHeight: 28
    radius: 7
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
    color: hov.hovered ? SetPal.buttonHover : SetPal.button
    readonly property string shown: {
        for (const o of options) if (o.value === value) return o.label
        return options.length ? options[0].label : ""
    }
    SetText { x: 12; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 40; px: 12.5; text: cb.shown }
    Canvas {
        width: 10; height: 6
        anchors.right: parent.right; anchors.rightMargin: 14; anchors.verticalCenter: parent.verticalCenter
        property color ink: SetPal.text
        onInkChanged: requestPaint()
        onPaint: { const g = getContext("2d"); g.reset(); g.fillStyle = ink; g.beginPath(); g.moveTo(0, 0); g.lineTo(10, 0); g.lineTo(5, 6); g.closePath(); g.fill() }
    }
    HoverHandler { id: hov; cursorShape: Qt.PointingHandCursor }
    TapHandler { enabled: cb.enabled; onTapped: pop.open() }
    C.Popup {
        id: pop
        y: cb.height + 4
        width: cb.width
        padding: 4
        background: Rectangle { radius: 8; color: SetPal.c("#1b1b1b", "#f8f8f8"); border.color: SetPal.c("#3c3c3c", "#d2d2d2") }
        contentItem: Column {
            Repeater {
                model: cb.options
                Rectangle {
                    required property var modelData
                    width: pop.width - 8; height: 24; radius: 4
                    color: modelData.value === cb.value ? SetPal.selection : ih.hovered ? SetPal.button : "transparent"
                    SetText { x: 8; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 16; px: 12.5; text: parent.modelData.label }
                    HoverHandler { id: ih }
                    TapHandler { onTapped: { cb.picked(parent.modelData.value); pop.close() } }
                }
            }
        }
    }
}
