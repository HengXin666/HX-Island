// SettingsGeneral: 通用: hover to switch pages, how the island starts with the session, where the config lives.
import QtQuick
import QtQuick.Layouts
import HxUi

Page {
    id: root
    required property QtObject controller
    title: "通用"
    subtitle: "改动立即写入配置文件, 岛不用重启"

    Card {
        title: "交互"
        SettingRow {
            iconName: "mouse"
            title: "悬停切换页面"
            text: "展开后鼠标在顶部的页面图标上停约 200 毫秒就切到那一页, 不用点"
            SettingSwitch { objectName: "hoverSwitch"; controller: root.controller; path: "general.hover_switch" }
        }
    }
    Card {
        title: "开机启动"
        SettingRow {
            iconName: "power"
            title: "随桌面会话启动"
            text: "岛是 systemd 用户服务 hx-island.service, 安装脚本已经启用; 想关掉或重新打开, 在终端运行 systemctl --user disable --now hx-island 或 systemctl --user enable --now hx-island"
        }
    }
    Card {
        title: "配置文件"
        SettingRow {
            iconName: "file-text"
            title: "config.json"
            text: root.controller.configPath
            Button {
                text: "打开文件夹"
                iconName: "folder-open"
                size: "sm"
                onClicked: Qt.openUrlExternally(root.controller.folderOf(root.controller.configPath))
            }
        }
        Text {
            Layout.fillWidth: true
            visible: root.controller.saveError !== ""
            text: root.controller.saveError
            color: Theme.destructive
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }
}
