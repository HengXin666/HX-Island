// TransientBar: the one-line body every transient activity shares, as 岛仔's notice strip (extras.rs draw_notice:
// 334 x 44, glyph at 22, title 11 semibold at 43 over a 10.5 grey line, capsules at the right; here at 520/419):
// the glyph at the left, a bold white line over a grey caption, both one line and elided, the actions as capsules
// at the right. It fills what it is given and centres itself vertically, so the island never grows for it.
//   TransientBar { icon: "droplet"; accent: Theme.info; title: card.title; caption: card.subtitle; actions: card.actions }
import QtQuick
import QtQuick.Layouts
import HxUi

Item {
    id: root
    property string icon: ""
    property color accent: Theme.brand
    property color iconTint: accent
    property int iconSize: 24
    property string title: ""
    property color titleColor: "#ffffff"
    property int titleElide: Text.ElideRight
    property string caption: ""
    property color captionColor: "#8e8e93"
    property var actions: []
    property bool enabled_: true
    property real actionsShare: 0.55 // the most of the width the capsules may take
    default property alias trailing: extra.data // between the text and the capsules (a level, a badge)
    signal triggered(string actionId)
    implicitWidth: 414
    implicitHeight: 55

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 18
        anchors.rightMargin: 16
        spacing: 12

        CardIcon {
            visible: root.icon !== "" && drawable
            Layout.preferredWidth: root.iconSize
            Layout.preferredHeight: root.iconSize
            icon: root.icon
            size: root.iconSize
            tint: root.iconTint
            radius: 6
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 40
            spacing: 2
            Text {
                Layout.fillWidth: true
                text: root.title
                textFormat: Text.PlainText
                color: root.titleColor
                font.pixelSize: Theme.fontLarge
                font.weight: Font.Bold
                elide: root.titleElide
                maximumLineCount: 1
            }
            Text {
                Layout.fillWidth: true
                visible: text !== ""
                text: root.caption
                textFormat: Text.PlainText
                color: root.captionColor
                font.pixelSize: Theme.fontSmall
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
                maximumLineCount: 1
            }
        }
        Row {
            id: extra
            visible: children.length > 0
            Layout.alignment: Qt.AlignVCenter
            spacing: 8
        }
        TransientActions {
            Layout.preferredWidth: Math.min(implicitWidth, root.width * root.actionsShare)
            Layout.preferredHeight: implicitHeight
            visible: (root.actions || []).length > 0
            actions: root.actions
            accent: root.accent
            enabled_: root.enabled_
            onTriggered: id => root.triggered(id)
        }
    }
}
