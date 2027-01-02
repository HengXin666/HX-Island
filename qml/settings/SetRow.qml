// SetRow: a switch row: title 13 over a description 11.5 gray 185 (2 apart, wrapped), the switch at the right,
// 16 from the text; 2 above and below (daozai src/extras.rs:1627 setting_row).
//   SetRow { title: "时间"; description: "关闭后仍可在展开顶栏查看"; checked: on; onToggled: v => ... }
import QtQuick
import QtQuick.Layouts

Item {
    id: row
    property string title
    property string description
    property bool checked: false
    property real indent: 0
    signal toggled(bool value)
    Layout.fillWidth: true
    implicitHeight: Math.max(texts.implicitHeight, 28) + 4
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
    Column {
        id: texts
        x: row.indent; y: (row.height - height) / 2
        width: row.width - row.indent - 34 - 16 - 8
        spacing: 2
        SetText { width: parent.width; px: 13; text: row.title; wrapMode: Text.Wrap }
        SetText { width: parent.width; px: 11.5; text: row.description; color: SetPal.rowDesc; wrapMode: Text.Wrap; visible: text !== "" }
    }
    SetSwitch {
        anchors.right: parent.right
        anchors.rightMargin: 8 // egui's add_space leaves the item spacing at the right (extras.rs:1633)
        anchors.verticalCenter: texts.verticalCenter
        checked: row.checked
        enabled: row.enabled
        name: row.title
        hint: row.description
        onToggled: v => row.toggled(v)
    }
}
