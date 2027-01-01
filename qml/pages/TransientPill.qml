// TransientPill: one action of a transient activity as 岛仔's capsule (extras.rs notice_button: 20 tall, grey 35,
// 10.5 semibold white, at 520/419 scale): dark #2c2c2e with white words and an optional glyph; the primary action
// is the activity's accent, solid. Danger keeps the dark capsule with red words.
//   TransientPill { text: "喝一口"; iconName: "droplet"; primary: true; accent: Theme.info; onClicked: ... }
import QtQuick
import QtQuick.Controls.Basic as B
import HxUi

B.AbstractButton {
    id: root
    property string iconName: ""
    property bool primary: false
    property bool danger: false
    property color accent: Theme.brand
    property int pillHeight: 25
    property int fontSize: Theme.fontSmall
    readonly property color fill: primary ? accent : "#2c2c2e"
    // on a light accent (pink, amber, green) the words go dark, as Theme.brandForeground does
    readonly property bool lightFill: primary && (0.2126 * accent.r + 0.7152 * accent.g + 0.0722 * accent.b) > 0.62
    readonly property color ink: lightFill ? "#111114" : danger ? "#ff6b6b" : "#ffffff"
    implicitHeight: pillHeight
    implicitWidth: Math.ceil(row.implicitWidth) + Math.round(pillHeight * 0.96)
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : 0.4
    Accessible.name: text

    background: Rectangle {
        radius: height / 2
        color: root.fill
        opacity: root.pressed ? 0.75 : root.hovered ? 0.9 : 1
        FocusRing { shown: root.visualFocus; radius: parent.radius + 3 }
    }
    contentItem: Item {
        scale: root.pressed ? 0.94 : 1
        Behavior on scale { NumberAnimation { duration: Theme.durFast; easing.type: Easing.OutQuad } }
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 5
            Icon {
                visible: root.iconName !== "" && Icons.path(root.iconName) !== ""
                anchors.verticalCenter: parent.verticalCenter
                name: visible ? root.iconName : ""
                size: Math.round(root.fontSize * 1.1)
                color: root.ink
                strokeWidth: 2.2
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: root.text
                textFormat: Text.PlainText
                color: root.ink
                font.pixelSize: root.fontSize
                font.weight: Font.DemiBold
            }
        }
    }
}
