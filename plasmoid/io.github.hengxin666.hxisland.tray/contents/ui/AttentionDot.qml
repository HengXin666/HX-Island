// The small accent dot of an item that asks for attention; grows in and out
import QtQuick
import org.kde.kirigami as Kirigami

Rectangle {
    property bool on: false
    width: Math.round(Kirigami.Units.smallSpacing * 1.75)
    height: width
    radius: width / 2
    color: Kirigami.Theme.highlightColor
    border.width: 1
    border.color: Kirigami.Theme.backgroundColor
    scale: on ? 1 : 0
    visible: scale > 0
    Behavior on scale {
        NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutBack }
    }
}
