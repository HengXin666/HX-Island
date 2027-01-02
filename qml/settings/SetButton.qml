// SetButton: 岛仔's settings button: height 28, radius 7, padding 12, fill rgb(50,50,54) → rgb(65,65,71) on hover
// (daozai src/extras.rs:1759 settings_apply_style). `flat` is egui's frame(false) text button.
//   SetButton { text: "打开"; onClicked: ... }
import QtQuick

Rectangle {
    id: b
    property string text
    property real px: 12.5
    property bool flat: false
    property color fill: SetPal.button
    property color ink: SetPal.text
    property real minWidth: 0
    property real fixedHeight: 28
    signal clicked()
    activeFocusOnTab: enabled
    Accessible.role: Accessible.Button
    Accessible.name: b.text
    Accessible.onPressAction: if (b.enabled) b.clicked()
    Keys.onSpacePressed: if (b.enabled) b.clicked()
    Keys.onReturnPressed: if (b.enabled) b.clicked()
    border.width: activeFocus ? 2 : 0 // keyboard focus ring
    border.color: SetPal.accent
    implicitWidth: Math.max(minWidth, label.implicitWidth + 24)
    implicitHeight: fixedHeight
    radius: 7
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
    color: flat ? (hover.hovered && b.enabled ? SetPal.button : "transparent") : hover.hovered && b.enabled ? SetPal.buttonHover : fill
    SetText { id: label; anchors.centerIn: parent; px: b.px; text: b.text; color: b.ink }
    HoverHandler { id: hover; cursorShape: b.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
    TapHandler { enabled: b.enabled; onTapped: b.clicked() }
}
