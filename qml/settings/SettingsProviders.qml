// SettingsProviders: 提供者: every provider on or off (providers.<id>.enabled). Off means the provider is not
// started at all: no files watched, no bus names, no requests.
import QtQuick
import QtQuick.Layouts
import HxUi

Page {
    id: root
    required property QtObject controller
    title: "提供者"
    subtitle: "关掉的提供者根本不启动, 它的卡片和页面也不出现"

    Card {
        Repeater {
            model: root.controller.providers
            SettingRow {
                required property var modelData
                required property int index
                divider: index > 0
                title: modelData.title
                text: modelData.text
                SettingSwitch {
                    objectName: "provider-" + modelData.id
                    controller: root.controller
                    path: "providers." + modelData.id + ".enabled"
                }
            }
        }
    }
}
