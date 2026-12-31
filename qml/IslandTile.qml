// IslandTile: the one block a page puts its rows and cells on (岛仔's card colour): #161618 on the island's black,
// Theme.radiusMd corners, Theme.space3 inside. Its height follows what it holds, its width what it is given; what
// it holds is clipped to it. `highlight` lifts it a step for the selected or current row.
//   IslandTile { Layout.fillWidth: true; ColumnLayout { IslandText { role: "strong"; text: "微信" } } }
import QtQuick
import HxUi

Rectangle {
    id: root
    property int padding: Theme.space3
    property bool highlight: false
    default property alias content: inner.data
    radius: Theme.radiusMd
    color: highlight ? "#222226" : "#161618"
    clip: true
    // what it holds fills its inner width, so the texts in it elide at the tile's edge
    Component.onCompleted: {
        for (let i = 0; i < inner.children.length; ++i)
            inner.children[i].width = Qt.binding(() => inner.width)
    }
    implicitWidth: (inner.children.length ? inner.children[0].implicitWidth : 0) + 2 * padding
    implicitHeight: inner.childrenRect.height + 2 * padding
    Item {
        id: inner
        x: root.padding
        y: root.padding
        width: root.width - 2 * root.padding
        height: root.height - 2 * root.padding
    }
}
