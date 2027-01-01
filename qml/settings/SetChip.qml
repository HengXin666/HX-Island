// SetChip: the 已开启 / 已关闭 state chip: height 20, radius 10, 11.5, 8 each side (daozai src/extras.rs:1749).
import QtQuick

Rectangle {
    property bool on: true
    implicitWidth: t.implicitWidth + 16
    implicitHeight: 20
    radius: 10
    color: on ? SetPal.chipOnFill : SetPal.chipOffFill
    SetText { id: t; anchors.centerIn: parent; px: 11.5; text: parent.on ? "已开启" : "已关闭"; color: parent.on ? SetPal.chipOnText : SetPal.chipOffText }
}
