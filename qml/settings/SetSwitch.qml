// SetSwitch: 岛仔's switch: 34×20 pill, green rgb(48,184,92) on, knob r 7 white with a soft shadow
// (daozai src/extras.rs:1601 switch).
//   SetSwitch { checked: on; onToggled: v => ... }
import QtQuick

Item {
    id: sw
    property bool checked: false
    // what a screen reader says (SetRow passes its title and description)
    property string name
    property string hint
    signal toggled(bool value)
    activeFocusOnTab: enabled
    Accessible.role: Accessible.CheckBox
    Accessible.name: sw.name
    Accessible.description: sw.hint
    Accessible.checkable: true
    Accessible.checked: sw.checked
    Accessible.onToggleAction: if (sw.enabled) sw.toggled(!sw.checked)
    Accessible.onPressAction: if (sw.enabled) sw.toggled(!sw.checked)
    Keys.onSpacePressed: if (sw.enabled) sw.toggled(!sw.checked)
    Keys.onReturnPressed: if (sw.enabled) sw.toggled(!sw.checked)
    implicitWidth: 34; implicitHeight: 20
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
    Rectangle { anchors.fill: parent; radius: 10; color: sw.checked ? SetPal.switchOn : SetPal.switchOff }
    Rectangle { x: (sw.checked ? 34 - 10 : 10) - 7.5; y: 10.5 - 7.5; width: 15; height: 15; radius: 7.5; color: Qt.rgba(0, 0, 0, 35 / 255) }
    Rectangle { x: (sw.checked ? 34 - 10 : 10) - 7; y: 10 - 7; width: 14; height: 14; radius: 7; color: "#ffffff" }
    Rectangle { // keyboard focus ring
        visible: sw.activeFocus
        anchors.fill: parent; anchors.margins: -3
        radius: 13; color: "transparent"; border.width: 2; border.color: SetPal.accent
    }
    TapHandler { enabled: sw.enabled; onTapped: sw.toggled(!sw.checked) }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
