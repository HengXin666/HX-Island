// WbCard: the workbench's right-column list card (#1c1c1e, radius 14), as 岛仔's todo and clip lists. It holds a
// vertical list of fixed-height rows (wheel or drag to scroll, a thin bar while there is more), or, with no rows, one
// grey line saying what would be here.
//   WbCard { model: rows; rowHeight: 32; empty: "还没有待办"; delegate: ... }
import QtQuick
import HxUi

Rectangle {
    id: root
    property alias model: list.model
    property alias delegate: list.delegate
    property alias list: list
    property int rowHeight: 32
    property string empty: ""
    property int inset: 6
    default property alias overlay: extra.data
    readonly property int count: list.count
    readonly property real rowWidth: list.width - (list.more ? 6 : 0)
    color: "#1c1c1e"
    radius: 14
    clip: true
    // a clip alone does not hold for icons under every renderer (rows past the card's edge still drew): the layer does
    layer.enabled: true

    ListView {
        id: list
        objectName: "wbList"
        readonly property bool more: contentHeight > height + 0.5
        x: root.inset
        y: root.inset
        width: root.width - 2 * root.inset
        height: root.height - 2 * root.inset
        clip: true
        interactive: more
        boundsBehavior: Flickable.StopAtBounds
        // the rows stay pressed flat against the card's top, the way 岛仔 lists them
        spacing: 0
    }
    Rectangle { // where the list is: a 2 px bar on the right while rows run past the card
        visible: list.more
        x: root.width - 5
        y: list.y + list.visibleArea.yPosition * list.height
        width: 2
        height: Math.max(12, list.visibleArea.heightRatio * list.height)
        radius: 1
        color: Qt.rgba(1, 1, 1, 0.28)
    }
    Text {
        objectName: "wbEmpty"
        visible: list.count === 0 && root.empty !== ""
        anchors.centerIn: parent
        width: parent.width - 24
        horizontalAlignment: Text.AlignHCenter
        text: root.empty
        color: "#8e8e93"
        font.pixelSize: 12
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }
    Item { id: extra; anchors.fill: parent }
}
