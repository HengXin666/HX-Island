// SettingsQuota: AI 额度: the DeepSeek key file (picked with a file dialog; the key itself never enters config.json),
// the balance URL, when the pill warns, where Claude Code and Codex keep their files.
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import HxUi

Page {
    id: root
    required property QtObject controller
    title: "AI 额度"
    subtitle: "只读本机文件; DeepSeek 余额只在配了 key 文件时查"
    function v(path) { root.controller.revision; return root.controller.value(path) }

    FileDialog {
        id: keyDialog
        title: "选择 DeepSeek key 文件"
        currentFolder: root.controller.folderOf(root.v("providers.aiquota.deepseek_key_file") || "")
        onAccepted: root.controller.setValue("providers.aiquota.deepseek_key_file", root.controller.pathFromUrl(selectedFile))
    }

    Card {
        title: "DeepSeek / OpenAI 兼容余额"
        SettingRow {
            iconName: "key"
            title: "key 文件"
            text: (root.v("providers.aiquota.deepseek_key_file") || "") !== "" ? root.v("providers.aiquota.deepseek_key_file")
                                                                              : "未设置: 不查余额。文件第一行是 key, 建议权限 600"
            Button {
                objectName: "keyFilePick"
                text: "选择…"
                iconName: "folder-open"
                size: "sm"
                onClicked: keyDialog.open()
            }
            Button {
                visible: (root.v("providers.aiquota.deepseek_key_file") || "") !== ""
                text: "清除"
                size: "sm"
                kind: "ghost"
                onClicked: root.controller.setValue("providers.aiquota.deepseek_key_file", "")
            }
        }
        SettingRow {
            divider: true
            iconName: "link"
            title: "余额地址"
            SettingField { controller: root.controller; path: "providers.aiquota.deepseek_url"; implicitWidth: 300 }
        }
    }
    Card {
        title: "提醒"
        SettingRow {
            iconName: "gauge"
            title: "用到多少时提醒 (%)"
            text: "某个窗口用到这个比例以上, 收起的岛显示剩余额度"
            SettingField { controller: root.controller; path: "providers.aiquota.alert_pct"; number: true }
        }
        SettingRow {
            divider: true
            iconName: "timer"
            title: "快重置 (分钟)"
            text: "用过一半且这么多分钟内重置时也提醒"
            SettingField { controller: root.controller; path: "providers.aiquota.soon_min"; number: true }
        }
    }
    Card {
        title: "本机目录"
        SettingRow {
            iconName: "folder"
            title: "Codex"
            SettingField { controller: root.controller; path: "providers.aiquota.codex_dir"; implicitWidth: 260 }
        }
        SettingRow {
            divider: true
            iconName: "folder"
            title: "Claude Code"
            SettingField { controller: root.controller; path: "providers.aiquota.claude_dir"; implicitWidth: 260 }
        }
    }
}
