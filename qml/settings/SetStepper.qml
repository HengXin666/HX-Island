// SetStepper: − field + : round 26×26 buttons rgb(48,48,51) with a 16 px sign, a 28 tall field between, 6 apart
// (daozai src/extras.rs:2160 number_stepper, 2185 time_stepper). `format` turns the value into the field text.
//   SetStepper { value: 25; from: 1; to: 120; step: 1; suffix: " 分钟"; onMoved: v => ... }
import QtQuick

Row {
    id: st
    property real value: 0
    property real from: 0
    property real to: 100
    property real step: 1
    property int decimals: 0
    property string suffix: ""
    property real fieldWidth: 76
    property bool wrap: false // the clock stepper goes round midnight
    property var format: null
    signal moved(real value)
    spacing: 6
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
    function shown(v) { return st.format ? st.format(v) : Number(v).toFixed(st.decimals) + st.suffix }
    function nudge(d) {
        let v = st.value + d
        if (st.wrap) v = ((v - st.from) % (st.to - st.from + 1) + (st.to - st.from + 1)) % (st.to - st.from + 1) + st.from
        else v = Math.max(st.from, Math.min(st.to, v))
        v = Math.round(v * Math.pow(10, st.decimals)) / Math.pow(10, st.decimals)
        if (v !== st.value) st.moved(v)
    }
    component Round: Rectangle {
        id: rb
        property string sign
        signal hit()
        width: 26; height: 26; radius: 13
        anchors.verticalCenter: parent.verticalCenter
        color: rh.hovered && rb.enabled ? SetPal.buttonHover : SetPal.stepper
        opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
        SetText { anchors.centerIn: parent; px: 16; text: rb.sign }
        HoverHandler { id: rh; cursorShape: Qt.PointingHandCursor }
        TapHandler { enabled: rb.enabled; onTapped: rb.hit() }
    }
    Round { sign: "−"; enabled: st.wrap || st.value > st.from; onHit: st.nudge(-st.step) }
    Rectangle {
        width: st.fieldWidth; height: 28; radius: 7
        color: SetPal.button
        SetText { anchors.centerIn: parent; width: parent.width - 8; horizontalAlignment: Text.AlignHCenter; px: 12.5; text: st.shown(st.value) }
        WheelHandler { onWheel: e => st.nudge(e.angleDelta.y > 0 ? st.step : -st.step) }
    }
    Round { sign: "+"; enabled: st.wrap || st.value < st.to; onHit: st.nudge(st.step) }
}
