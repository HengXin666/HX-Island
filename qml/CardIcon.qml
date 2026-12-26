// CardIcon: a card's `icon`: a picture (file:, qrc:, http: album art) in an Avatar, else a Lucide name via Icon.
//   CardIcon { icon: card.icon; title: card.title; size: 22 }
import QtQuick
import HxUi

Item {
    id: root
    property string icon: ""
    property string title: ""
    property int size: 20
    property color tint: Theme.brand
    readonly property bool picture: /^(file|qrc|https?):/.test(icon)
    implicitWidth: size
    implicitHeight: size

    Avatar {
        visible: root.picture
        anchors.fill: parent
        size: root.size
        source: root.picture ? root.icon : ""
        name: root.title
    }
    Icon {
        visible: !root.picture
        anchors.centerIn: parent
        name: root.icon !== "" ? root.icon : "sparkles"
        size: Math.round(root.size * 0.8)
        color: root.tint
    }
}
