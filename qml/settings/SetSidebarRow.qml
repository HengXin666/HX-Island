// SetSidebarRow: one sidebar entry: 23×23 icon centred 21 from the left, name 13 at x 40, selected rgb(43,43,46) /
// hover rgb(30,30,33) radius 7 (daozai src/extras.rs:2713 settings_sidebar_row).
import QtQuick

Item {
    id: r
    property string icon
    property string name
    property bool selected: false
    signal clicked()
    implicitHeight: 26
    Rectangle { anchors.fill: parent; radius: 7; visible: r.selected || hov.hovered; color: r.selected ? SetPal.sideSelected : SetPal.sideHover }
    Image {
        x: 21 - 11.5; y: (r.height - 23) / 2; width: 23; height: 23
        source: "assets/settings-icons/" + r.icon + ".png"
        sourceSize: Qt.size(72, 72)
        smooth: true; mipmap: true
    }
    SetText { x: 40; width: r.width - 45; anchors.verticalCenter: parent.verticalCenter; px: 13; text: r.name; color: r.selected ? SetPal.text : SetPal.sideText }
    HoverHandler { id: hov; cursorShape: Qt.PointingHandCursor }
    TapHandler { onTapped: r.clicked() }
}
