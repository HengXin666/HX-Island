// SetLabel: the small heading above a card: 9 above, 11.5 gray 185, 2 below (daozai src/extras.rs:1848 settings_label).
//   SetLabel { text: "岛上显示" }
import QtQuick
import QtQuick.Layouts

Item {
    property alias text: t.text
    Layout.fillWidth: true
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
    implicitHeight: 9 + t.implicitHeight + 2
    SetText { id: t; y: 9; width: parent.width; px: 11.5; color: SetPal.label }
}
