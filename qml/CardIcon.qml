// CardIcon: a card's `icon` on the black island: a picture (file:, qrc: album art) as a rounded image, a remote one
// (http:) as a plain image, else a Lucide glyph in `tint` (white by default). No background behind a glyph.
//   CardIcon { icon: card.icon; size: 22; radius: 6 }
import QtQuick
import HxUi

Item {
    id: root
    property string icon: ""
    property int size: 20
    property real radius: size * 0.27
    property color tint: "#ffffff"
    property real glyphScale: 0.82
    readonly property bool local: /^(file|qrc):/.test(icon)
    readonly property bool remote: /^https?:/.test(icon)
    readonly property bool picture: local || remote
    implicitWidth: size
    implicitHeight: size

    RoundedImage {
        visible: root.local
        anchors.fill: parent
        source: root.local ? root.icon : ""
        radius: root.radius
    }
    Image {
        visible: root.remote
        anchors.fill: parent
        source: root.remote ? root.icon : ""
        sourceSize: Qt.size(root.size * 2, root.size * 2)
        fillMode: Image.PreserveAspectCrop
    }
    Icon {
        visible: !root.picture
        anchors.centerIn: parent
        name: root.icon !== "" ? root.icon : "sparkles"
        size: Math.round(root.size * root.glyphScale)
        color: root.tint
    }
}
