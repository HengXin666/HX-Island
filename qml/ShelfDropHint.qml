// ShelfDropHint: the shelf's drop target, shown while files are dragged over the island: a dashed rounded frame
// (its dashes march while it shows) around the tray glyph and the words. Its own size is the drop pill's inside;
// fill a bigger area (the open island) with anchors and it frames that.
//   ShelfDropHint { anchors.centerIn: parent; detail: true }
//   ShelfDropHint { anchors.fill: parent; anchors.margins: 14; detail: false }
import QtQuick
import QtQuick.Shapes
import HxUi

Item {
    id: root
    property bool detail: true
    implicitWidth: 284
    implicitHeight: 68

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            id: frame
            readonly property real r: Math.min(18, root.height / 2 - 1)
            readonly property real w: root.width - 1
            readonly property real h: root.height - 1
            fillColor: Qt.rgba(1, 1, 1, 0.04)
            strokeColor: Qt.rgba(1, 1, 1, 0.7)
            strokeWidth: 1.4
            strokeStyle: ShapePath.DashLine
            dashPattern: [4, 3]
            startX: 0.5 + frame.r; startY: 0.5
            PathLine { x: frame.w + 0.5 - frame.r; y: 0.5 }
            PathArc { x: frame.w + 0.5; y: 0.5 + frame.r; radiusX: frame.r; radiusY: frame.r }
            PathLine { x: frame.w + 0.5; y: frame.h + 0.5 - frame.r }
            PathArc { x: frame.w + 0.5 - frame.r; y: frame.h + 0.5; radiusX: frame.r; radiusY: frame.r }
            PathLine { x: 0.5 + frame.r; y: frame.h + 0.5 }
            PathArc { x: 0.5; y: frame.h + 0.5 - frame.r; radiusX: frame.r; radiusY: frame.r }
            PathLine { x: 0.5; y: 0.5 + frame.r }
            PathArc { x: 0.5 + frame.r; y: 0.5; radiusX: frame.r; radiusY: frame.r }
            NumberAnimation on dashOffset {
                running: root.visible && !Theme.reducedMotion
                from: 7; to: 0
                duration: 700
                loops: Animation.Infinite
            }
        }
    }
    Row {
        anchors.centerIn: parent
        spacing: Theme.space3
        Icon { id: glyph; anchors.verticalCenter: parent.verticalCenter; name: "inbox"; size: 24; color: "#ffffff" }
        Column {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(Math.max(title.implicitWidth, detailText.implicitWidth),
                            root.width - 2 * Theme.space4 - glyph.width - Theme.space3)
            spacing: 2
            Text {
                id: title
                width: parent.width
                text: "松手放进置物架"
                color: "#ffffff"
                font.pixelSize: Theme.fontBody
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                id: detailText
                visible: root.detail
                width: parent.width
                text: "只记住位置, 不复制文件"
                color: Qt.rgba(1, 1, 1, 0.55)
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
            }
        }
    }
}
