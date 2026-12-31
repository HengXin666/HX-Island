// UnreadBadge: a red unread count as on a phone's app icon ("99+" past 99), tabular digits, a black ring when it sits
// on top of an icon so the two read apart. Takes no room at 0.
//   UnreadBadge { count: group.unread; ring: true }
import QtQuick
import HxUi

Rectangle {
    id: root
    property int count: 0
    property bool ring: false
    property int pixelSize: Theme.fontCaption - 1
    readonly property string label: count > 99 ? "99+" : String(count)
    visible: count > 0
    implicitHeight: pixelSize + 6 + (ring ? 4 : 0)
    implicitWidth: Math.max(implicitHeight, digits.implicitWidth + 8 + (ring ? 4 : 0))
    radius: height / 2
    color: Theme.destructive
    border.width: ring ? 2 : 0
    border.color: "#000000"

    Text {
        id: digits
        anchors.centerIn: parent
        text: root.label
        color: Theme.onSolid
        font.pixelSize: root.pixelSize
        font.weight: Font.DemiBold
        font.features: { "tnum": 1 }
    }
}
