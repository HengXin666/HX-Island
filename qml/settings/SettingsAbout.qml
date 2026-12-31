// SettingsAbout: 关于: the version, the project page, the config file.
import QtQuick
import QtQuick.Layouts
import HxUi

Page {
    id: root
    required property QtObject controller
    title: "关于"

    Card {
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.space4
            Image {
                source: "qrc:/qt/qml/IslandUi/assets/hx-island.png"
                sourceSize: Qt.size(48, 48)
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: "HX-Island"
                    color: Theme.foreground
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    objectName: "aboutVersion"
                    Layout.fillWidth: true
                    text: "版本 " + (root.controller.version || "未知")
                    color: Theme.mutedForeground
                    font.pixelSize: Theme.fontBody
                    elide: Text.ElideRight
                }
            }
        }
        SettingRow {
            divider: true
            iconName: "external-link"
            title: "项目主页"
            text: "github.com/HengXin666/HX-Island"
            Button {
                text: "打开"
                size: "sm"
                onClicked: Qt.openUrlExternally("https://github.com/HengXin666/HX-Island")
            }
        }
        SettingRow {
            divider: true
            iconName: "file-text"
            title: "配置文件"
            text: root.controller.configPath
        }
    }
}
