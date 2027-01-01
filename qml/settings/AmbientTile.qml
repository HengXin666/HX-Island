// AmbientTile: one choice of the 氛围光 settings (a placement or a style) as its own live preview with its name under
// it; the selected one has a ring. Tap to pick.
//   AmbientTile { name: "节拍涟漪"; selected: cur === "ripple"; audio: demo; card: demo.card; style: "ripple"; onPicked: ... }
import QtQuick

Item {
    id: tile
    property string name
    property bool selected: false
    property alias audio: pv.audio
    property alias card: pv.card
    property alias placement: pv.placement
    property alias style: pv.style
    property alias intensity: pv.intensity
    property alias colors: pv.colors
    signal picked()
    implicitHeight: frame.height + 6 + label.implicitHeight
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
    Rectangle {
        id: frame
        width: tile.width
        height: Math.round(width * 0.56)
        radius: 8
        color: "transparent"
        border.width: tile.selected ? 2 : 1
        border.color: tile.selected ? "#0a84ff" : SetPal.sideLine
        AmbientPreview { id: pv; anchors.fill: parent; anchors.margins: 3 }
    }
    SetText {
        id: label
        anchors.top: frame.bottom; anchors.topMargin: 6
        width: tile.width
        horizontalAlignment: Text.AlignHCenter
        px: 12
        text: tile.name
        elide: Text.ElideRight
        color: tile.selected ? SetPal.text : SetPal.rowDesc
    }
    TapHandler { onTapped: tile.picked() }
}
