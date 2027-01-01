// SetField: egui's TextEdit in the settings: fill rgb(25,25,28) (extreme bg), radius 6, margin 10×7, hint in
// the weak colour.
//   SetField { placeholder: "输入城市名称搜索"; onAccepted: ... }
import QtQuick
import QtQuick.Controls.Basic as C

C.TextField {
    id: f
    property string placeholder
    implicitHeight: 32
    leftPadding: 10; rightPadding: 10; topPadding: 7; bottomPadding: 7
    color: SetPal.text
    font.pointSize: 12.5 * 0.75
    placeholderText: f.placeholder
    placeholderTextColor: SetPal.weak
    selectionColor: SetPal.selection
    selectByMouse: true
    // a click gives the field keyboard focus, so the compositor's input method (text-input-v3) attaches to it
    focusPolicy: Qt.StrongFocus
    activeFocusOnPress: true
    background: Rectangle { radius: 6; color: SetPal.field; border.width: f.activeFocus ? 1 : 0; border.color: SetPal.selection }
}
