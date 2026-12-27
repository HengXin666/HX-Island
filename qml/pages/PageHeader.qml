// PageHeader: the top of an expanded page: a glyph or art, a white title and a 60 % subtitle, and on the right an
// optional trailing text (big value) or item.
//   PageHeader { icon: "globe"; title: card.title; subtitle: card.subtitle; trailing: card.value }
import QtQuick
import QtQuick.Layouts
import HxUi

RowLayout {
    id: root
    property string icon: ""
    property color tint: "#ffffff"
    property int iconSize: 22
    property string title
    property string subtitle
    property color titleColor: "#ffffff"
    property string trailing: ""
    property int trailingSize: Theme.fontStat
    default property alias extra: slot.data
    spacing: Theme.space3

    CardIcon {
        id: glyph
        visible: root.icon !== "" && drawable
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: 1
        icon: root.icon
        size: root.iconSize
        tint: root.tint
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 1
        Text {
            Layout.fillWidth: true
            text: root.title
            color: root.titleColor
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
        Text {
            Layout.fillWidth: true
            visible: text !== ""
            text: root.subtitle
            color: Qt.rgba(1, 1, 1, 0.6)
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
    }
    Text {
        visible: root.trailing !== ""
        text: root.trailing
        color: "#ffffff"
        font.pixelSize: root.trailingSize
        font.weight: Font.DemiBold
        font.features: { "tnum": 1 }
    }
    Item {
        id: slot
        visible: children.length > 0
        implicitWidth: childrenRect.width
        implicitHeight: childrenRect.height
    }
}
