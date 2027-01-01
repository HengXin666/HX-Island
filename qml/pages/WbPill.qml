// WbPill: the workbench's capsule button, as 岛仔's 加一个 / 改一下: dark grey with white words and an optional
// icon; `primary` fills it with the section's accent (the one action that says yes); `on` marks a toggle that is on.
//   WbPill { iconName: "plus-fill"; text: "加一个"; onClicked: ... }
import QtQuick
import QtQuick.Controls.Basic as B
import HxUi

B.AbstractButton {
    id: root
    property string iconName: ""
    property bool primary: false
    property bool on: false
    property color accent: Theme.brand
    property color danger: Theme.destructive
    property bool warn: false // a second tap confirms (清空): red until then
    property string tip: ""
    readonly property color fill: warn ? danger : primary ? accent : on ? Qt.rgba(accent.r, accent.g, accent.b, 0.22) : "#2c2c2e"
    implicitWidth: Math.max(implicitHeight, (iconName === "plus-fill" ? 15 + 5 : iconName !== "" ? 13 + 5 : 0) + label.implicitWidth + 2 * 11)
    implicitHeight: 26
    hoverEnabled: true
    focusPolicy: Qt.NoFocus
    Accessible.name: text
    B.ToolTip.visible: hovered && tip !== ""
    B.ToolTip.delay: 600
    B.ToolTip.text: tip

    background: Rectangle {
        radius: height / 2
        color: root.hovered ? Qt.lighter(root.fill, root.primary || root.warn ? 1.1 : 1.35) : root.fill
        Behavior on color { ColorAnimation { duration: Theme.durFast } }
    }
    contentItem: Item {
        scale: root.pressed ? 0.95 : 1
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 5
            Rectangle { // 岛仔's 加一个: a white disc with a black plus
                visible: root.iconName === "plus-fill"
                anchors.verticalCenter: parent.verticalCenter
                width: 15; height: 15; radius: 7.5
                color: "#ffffff"
                Icon { anchors.centerIn: parent; name: "plus"; size: 11; strokeWidth: 3.2; color: "#2c2c2e" }
            }
            Icon {
                id: glyph
                visible: root.iconName !== "" && root.iconName !== "plus-fill"
                anchors.verticalCenter: parent.verticalCenter
                name: root.iconName
                size: 13
                strokeWidth: 2.4
                color: root.on && !root.primary ? root.accent : "#ffffff"
            }
            Text {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, Math.max(0, root.width - 16 - (root.iconName !== "" ? 18 : 0)))
                text: root.text
                color: root.on && !root.primary ? root.accent : "#ffffff"
                font.pixelSize: root.height < 24 ? 12 : 13 // the small ones on the switch's line
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }
    }
}
