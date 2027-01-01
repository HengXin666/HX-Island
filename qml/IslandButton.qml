// IslandButton: the island's capsule button (岛仔 「加一个」「改一下」, spec §4): a glyph and a word on dark grey
// #2c2c2e, or filled with the page's accent when it is the page's main action. One line; the word elides when the
// button is given less room than it wants.
//   IslandButton { icon: "plus"; text: "加一个"; onClicked: ... }
//   IslandButton { icon: "play"; primary: true; accent: "#fd685c"; onClicked: ... }
import QtQuick
import HxUi
import "island.js" as Island

Rectangle {
    id: root
    property string icon: ""
    property string text: ""
    property bool primary: false
    property color accent: "#ffffff"
    property bool enabled: true
    signal clicked()
    readonly property color ink: primary && Qt.colorEqual(accent, "#ffffff") ? "#000000" : "#ffffff"
    implicitHeight: 32
    implicitWidth: row.implicitWidth + (label.text !== "" ? 28 : 20)
    radius: height / 2
    color: primary ? accent : hover.hovered ? Qt.lighter(Island.style.button, 1.3) : Island.style.button
    opacity: enabled ? 1 : 0.4
    scale: tap.pressed ? 0.96 : 1
    Row {
        id: row
        anchors.centerIn: parent
        width: Math.min(implicitWidth, root.width - 20)
        spacing: 6
        Icon {
            visible: root.icon !== ""
            anchors.verticalCenter: parent.verticalCenter
            name: root.icon
            size: 15
            color: root.ink
        }
        Text {
            id: label
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, row.width - (root.icon !== "" ? 21 : 0))
            text: root.text
            color: root.ink
            font.pixelSize: Island.style.body
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
    }
    HoverHandler { id: hover; enabled: root.enabled; cursorShape: Qt.PointingHandCursor }
    TapHandler { id: tap; enabled: root.enabled; onTapped: root.clicked() }
}
