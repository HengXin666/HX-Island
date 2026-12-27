// CardIcon: a card's `icon` on the black island: a picture (file:, qrc: album art) as a rounded image, a remote one
// (http:) as a plain image, "hx:face" as the island's mascot face (assets/face-128.png, round with alpha), else a
// Lucide glyph in `tint` (white by default). No background behind a glyph.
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
    readonly property bool face: icon === "hx:face"
    readonly property bool mic: icon === "hx:mic"
    readonly property bool picture: local || remote || face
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
    Loader { // the face only exists where it is shown
        active: root.face
        anchors.fill: parent
        sourceComponent: Image {
            source: "face.png"
            sourceSize: Qt.size(root.size * 2, root.size * 2) // 2x screens; the file is 128 px
            smooth: true
            mipmap: false
        }
    }
    Loader {
        active: root.mic
        anchors.centerIn: parent
        sourceComponent: MicGlyph { size: Math.round(root.size * root.glyphScale); color: root.tint }
    }
    Icon {
        visible: !root.picture && !root.mic && root.icon !== ""
        anchors.centerIn: parent
        name: root.icon
        size: Math.round(root.size * root.glyphScale)
        color: root.tint
    }
}
