// 关于: the version, the release page and the local data folder.
import QtQuick
import HxUi

Page {
    id: pg
    required property var s
    title: "关于"
    subtitle: "桌面顶部的音乐、专注、提醒与日程小助手"
    SettingsGroup {
        SettingRow {
            iconName: "info"
            title: "版本"; text: pg.s.controller.version || "—"
            Button { size: "sm"; kind: "ghost"; iconName: "external-link"; text: "发布页"; onClicked: Qt.openUrlExternally("https://github.com/HengXin666/HX-Island/releases") }
        }
        SettingRow {
            iconName: "folder-open"
            title: "本地数据目录"; text: String(pg.s.controller.configPath).replace(/\/[^\/]*$/, "")
            Button { size: "sm"; text: "打开"; onClicked: Qt.openUrlExternally("file://" + String(pg.s.controller.configPath).replace(/\/[^\/]*$/, "")) }
        }
        SettingRow { title: "界面"; text: "HX-UI-Qt · 图标 Lucide (ISC)" }
    }
}
