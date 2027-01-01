// SetControlRow: a label column (80 wide, 30 tall, Body 12.5) and the controls right after it, so every control in
// a card starts on one line (daozai src/extras.rs:2028 settings_control_row).
//   SetControlRow { title: "主题"; SetSegmented { ... } }
import QtQuick
import QtQuick.Layouts

Item {
    id: row
    property string title
    property real labelWidth: 80
    default property alias controls: box.data
    property alias spacing: box.spacing
    Layout.fillWidth: true
    implicitHeight: Math.max(30, box.implicitHeight + 3)
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
    SetText { id: lbl; anchors.verticalCenter: box.verticalCenter; px: 12.5; text: row.title; elide: Text.ElideNone }
    Row {
        id: box
        x: Math.max(row.labelWidth, lbl.implicitWidth + 8) + 8 // a long label pushes the controls (外部通知时长)
        y: (row.height - height) / 2 + 1
        spacing: 8
    }
}
