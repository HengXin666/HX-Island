// 关于 (daozai src/extras.rs tab 9): the version card. 岛仔's shop and 请小唐喝杯咖啡 cards are its author's and are
// left out; the credits name where the settings icons come from.
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    SetLabel { text: "HX-Island" }
    SetCard {
        Item {
            Layout.fillWidth: true
            implicitHeight: 28
            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                SetText { anchors.verticalCenter: parent.verticalCenter; px: 13; text: "版本 " + (sec.s.controller.version || "—") }
                Item { width: 4; height: 1 }
                SetButton { anchors.verticalCenter: parent.verticalCenter; flat: true; px: 12; ink: SetPal.weak; text: "自动更新"; onClicked: Qt.openUrlExternally("https://github.com/HengXin666/HX-Island/releases") }
                SetButton { anchors.verticalCenter: parent.verticalCenter; flat: true; px: 12; ink: SetPal.weak; text: "检查更新"; onClicked: Qt.openUrlExternally("https://github.com/HengXin666/HX-Island/releases/latest") }
            }
        }
        SetText { Layout.fillWidth: true; px: 12; wrapMode: Text.Wrap; text: "桌面顶部的音乐、专注、提醒与日程小助手。" }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            SetButton { text: "打开本地数据目录"; onClicked: Qt.openUrlExternally("file://" + String(sec.s.controller.configPath).replace(/\/[^\/]*$/, "")) }
            SetText { height: 28; verticalAlignment: Text.AlignVCenter; px: 11.5; color: SetPal.weak; text: "设置图标：岛仔 (MIT) · Lucide" }
            SetText { height: 28; verticalAlignment: Text.AlignVCenter; px: 11.5; text: "ISC" }
        }
    }
}
