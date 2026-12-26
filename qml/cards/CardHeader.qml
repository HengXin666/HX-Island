// CardHeader: icon, title and subtitle of a card, an optional trailing value, and 打开 when the card has openApp.
//   CardHeader { card: model; onOpenApp: hub.openApp(card.id) }
import QtQuick
import QtQuick.Layouts
import HxUi

RowLayout {
    id: root
    property var card
    property string trailing: ""
    property color tint: Theme.brand
    // the pastel accents need more depth on white
    readonly property color ink: Theme.dark ? tint : Qt.darker(tint, 1.4)
    property bool showOpen: true
    signal openApp()
    spacing: Theme.space3
    Layout.fillWidth: true

    Rectangle {
        implicitWidth: 34
        implicitHeight: 34
        radius: Theme.radiusMd
        color: Qt.rgba(root.tint.r, root.tint.g, root.tint.b, Theme.dark ? 0.16 : 0.14)
        CardIcon {
            anchors.centerIn: parent
            icon: root.card.icon || ""
            title: root.card.title || ""
            size: 22
            tint: root.ink
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 1
        Text {
            Layout.fillWidth: true
            text: root.card.title || ""
            color: Theme.foreground
            font.pixelSize: Theme.fontBody
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
        Text {
            Layout.fillWidth: true
            visible: text.length > 0
            text: root.card.subtitle || ""
            color: Theme.mutedForeground
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
    }
    Text {
        visible: root.trailing.length > 0
        text: root.trailing
        color: Theme.foreground
        font.pixelSize: Theme.fontSmall
        font.weight: Font.Medium
        font.features: { "tnum": 1 }
    }
    Button {
        visible: root.showOpen && !!root.card.openApp
        kind: "ghost"
        size: "sm"
        iconName: "external-link"
        text: "打开"
        onClicked: root.openApp()
    }
}
