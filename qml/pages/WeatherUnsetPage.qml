// WeatherUnsetPage: the weather page while no city is set (weather provider, detail.unset). The island does not
// locate the user by IP on its own any more (behind a proxy that finds the proxy's exit), so it sends nothing and
// says so: a pin, 未设置城市, one line why, and 去设置 which opens the settings window at 天气 (hub action
// "settings:weather", handled by the hub, not the provider).
//   WeatherUnsetPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

ColumnLayout {
    id: root
    objectName: "weatherUnsetPage"
    property var card
    property QtObject hub
    readonly property var action: (card.actions || []).length ? card.actions[0] : ({ id: "settings:weather", label: "去设置" })
    spacing: Theme.space3

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.space3
        Icon {
            Layout.alignment: Qt.AlignVCenter
            name: "map-pin"
            size: 32
            strokeWidth: 1.6
            color: Theme.mediaInk // the island is dark in either theme
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 2
            IslandText {
                objectName: "weatherUnsetTitle"
                role: "title"
                text: "未设置城市"
            }
            IslandText {
                role: "body"
                maxLines: 2
                text: "天气不会按 IP 自动定位, 选好城市后才去读预报"
            }
        }
    }

    Button {
        objectName: "weatherUnsetSettings"
        Layout.alignment: Qt.AlignLeft
        kind: "primary"
        iconName: "settings"
        text: root.action.label || "去设置"
        onClicked: if (root.hub) root.hub.activate(root.card.id, root.action.id)
    }
}
