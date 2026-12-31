// PageHeader: the top of an expanded page: a glyph or art, a white title (title role) and a 55 % subtitle (meta
// role), and on the right an optional trailing text (big value) or item, at most 45 % of the row; all one line, elided.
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
        Layout.minimumWidth: 0
        spacing: 1
        Text {
            Layout.fillWidth: true
            text: root.title
            color: root.titleColor
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            maximumLineCount: 1
        }
        Text {
            Layout.fillWidth: true
            visible: text !== ""
            text: root.subtitle
            color: Qt.rgba(1, 1, 1, 0.55)
            font.pixelSize: Theme.fontCaption
            elide: Text.ElideRight
            maximumLineCount: 1
        }
    }
    Text { // a big value: at most 45 % of the row, so the title keeps room
        visible: root.trailing !== ""
        Layout.maximumWidth: Math.round(root.width * 0.45)
        text: root.trailing
        color: "#ffffff"
        font.pixelSize: root.trailingSize
        font.weight: Font.DemiBold
        font.features: { "tnum": 1 }
        elide: Text.ElideRight
        maximumLineCount: 1
    }
    Item {
        id: slot
        visible: children.length > 0
        Layout.maximumWidth: Math.round(root.width * 0.45)
        clip: true
        implicitWidth: childrenRect.width
        implicitHeight: childrenRect.height
    }
}
