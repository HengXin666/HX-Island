// KeepOpenButton: 保持展开: while on, the island stays open when the pointer leaves it (dragging a file out of the
// shelf, copying from the clip list into another window); it resets each time the island opens.
//   KeepOpenButton { on: view.keepOpen; onToggled: view.keepOpen = !view.keepOpen }
import QtQuick
import HxUi

GlyphButton {
    id: root
    property bool on: false
    objectName: "keepOpen"
    text: "保持展开"
    size: Theme.fontSmall
    color: on ? Theme.brand : Qt.rgba(1, 1, 1, 0.5)
    tip: on ? "移开时收起" : "移开时也不收起"
    onClicked: root.toggled() // AbstractButton's own toggled(): declaring it again is a QML error (invalidOverride)
}
