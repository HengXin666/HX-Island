// One dbusmenu entry: a separator line, or [check or radio] [icon] label [shortcut] [submenu arrow] with Plasma's
// highlight under the pointer. Disabled entries are dimmed and do not react
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras
import org.kde.kirigami as Kirigami

Item {
    id: row
    property var node
    property bool iconColumn: false
    property bool toggleColumn: false
    property bool current: false
    signal chosen
    implicitHeight: node.separator ? Kirigami.Units.smallSpacing * 2 + 1 : Kirigami.Units.gridUnit * 1.75

    Kirigami.Separator {
        visible: row.node.separator
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Kirigami.Units.largeSpacing
        anchors.rightMargin: Kirigami.Units.largeSpacing
    }
    PlasmaExtras.Highlight {
        visible: !row.node.separator && row.node.enabled
        anchors.fill: parent
        hovered: true
        pressed: mouse.pressed
        opacity: mouse.containsMouse || row.current ? 1 : 0
        Behavior on opacity {
            NumberAnimation { duration: Kirigami.Units.shortDuration }
        }
    }
    RowLayout {
        visible: !row.node.separator
        anchors.fill: parent
        anchors.leftMargin: Kirigami.Units.largeSpacing
        anchors.rightMargin: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.largeSpacing
        opacity: row.node.enabled ? 1 : 0.45
        Item {
            visible: row.toggleColumn
            Layout.preferredWidth: Kirigami.Units.iconSizes.small
            Layout.preferredHeight: Kirigami.Units.iconSizes.small
            Kirigami.Icon {
                anchors.fill: parent
                visible: row.node.toggle === "checkmark" && row.node.checked
                source: "checkmark"
            }
            Rectangle {
                visible: row.node.toggle === "radio"
                anchors.centerIn: parent
                width: Math.round(parent.width * 0.62)
                height: width
                radius: width / 2
                color: "transparent"
                border.width: 1
                border.color: Kirigami.Theme.textColor
                opacity: row.node.checked ? 1 : 0.5
                Rectangle {
                    visible: row.node.checked
                    anchors.centerIn: parent
                    width: Math.round(parent.width * 0.5)
                    height: width
                    radius: width / 2
                    color: Kirigami.Theme.textColor
                }
            }
        }
        Kirigami.Icon {
            visible: row.iconColumn
            Layout.preferredWidth: Kirigami.Units.iconSizes.small
            Layout.preferredHeight: Kirigami.Units.iconSizes.small
            source: row.node.iconName
        }
        PlasmaComponents.Label {
            Layout.fillWidth: true
            text: row.node.label
            elide: Text.ElideRight
            textFormat: Text.PlainText
        }
        PlasmaComponents.Label {
            visible: row.node.shortcut !== ""
            text: row.node.shortcut
            opacity: 0.6
        }
        Kirigami.Icon {
            visible: row.node.submenu
            Layout.preferredWidth: Kirigami.Units.iconSizes.small
            Layout.preferredHeight: Kirigami.Units.iconSizes.small
            source: "go-next"
        }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: !row.node.separator && row.node.enabled
        hoverEnabled: true
        onClicked: row.chosen()
    }
}
