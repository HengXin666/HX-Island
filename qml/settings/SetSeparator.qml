// SetSeparator: egui's separator in a settings card: 6 px tall, a 1 px line rgb(52,52,57) in the middle.
import QtQuick
import QtQuick.Layouts

Item {
    Layout.fillWidth: true
    implicitHeight: 6
    Rectangle { y: 3; width: parent.width; height: 1; color: SetPal.separator }
}
