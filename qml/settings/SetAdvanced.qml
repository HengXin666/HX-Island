// SetAdvanced: 高级: a 34 tall row (13, gray 205) with a chevron at the right, folded by default; open shows its rows
// (daozai src/extras.rs:1729 settings_advanced).
//   SetAdvanced { SetRow { ... } }
import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: adv
    default property alias rows: body.data
    property bool open: false
    Layout.fillWidth: true
    spacing: 8
    Item {
        Layout.fillWidth: true
        implicitHeight: 34
        Rectangle { x: -6; width: parent.width + 12; height: parent.height; radius: 7; color: SetPal.advancedHover; visible: hov.hovered }
        SetText { anchors.verticalCenter: parent.verticalCenter; px: 13; text: "高级"; color: SetPal.advancedText }
        Canvas {
            id: chev
            width: 12; height: 12
            anchors.right: parent.right; anchors.rightMargin: 4
            anchors.verticalCenter: parent.verticalCenter
            property bool open: adv.open
            property color ink: SetPal.advancedText
            onOpenChanged: requestPaint()
            onInkChanged: requestPaint()
            onPaint: {
                const g = getContext("2d"); g.reset(); g.strokeStyle = ink; g.lineWidth = 1.6
                g.beginPath()
                if (open) { g.moveTo(1.5, 4); g.lineTo(6, 8.5); g.lineTo(10.5, 4) } else { g.moveTo(4, 1.5); g.lineTo(8.5, 6); g.lineTo(4, 10.5) }
                g.stroke()
            }
        }
        HoverHandler { id: hov; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: adv.open = !adv.open }
    }
    ColumnLayout { id: body; Layout.fillWidth: true; spacing: 8; visible: adv.open }
}
