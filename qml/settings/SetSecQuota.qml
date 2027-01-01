// AI 额度 (daozai src/extras.rs tab 11, quota_settings with no account: the three buttons). HX-Island reads Claude Code,
// Codex and DeepSeek (providers.aiquota); 添加账号 opens the DeepSeek key file row, 识别本机账号 the local folders it
// reads, 刷新额度 opens the page (it reads on open).
import QtQuick

SetSection {
    id: sec
    readonly property bool on: sec.s.moduleOn("quota")
    property string open: ""
    SetFeatureHeader { icon: "quota"; name: "AI 额度"; description: "每 3 分钟自动更新剩余额度"; on: sec.on; onOpen: sec.s.openPage("quota"); onEnable: sec.s.setModule("quota", true) }
    Item { implicitHeight: 4 }
    Row {
        enabled: sec.on
        spacing: 8
        SetButton { text: "＋ 添加账号"; onClicked: sec.open = sec.open === "add" ? "" : "add" }
        SetButton { text: "识别本机账号"; onClicked: sec.open = sec.open === "local" ? "" : "local" }
        SetButton { text: "刷新额度"; onClicked: sec.s.openPage("quota") }
    }
    Item { implicitHeight: 4; visible: sec.open !== "" }
    SetCard {
        visible: sec.open === "add"
        enabled: sec.on
        SetControlRow {
            title: "DeepSeek"
            SetField { width: 300; text: sec.s.val("providers.aiquota.deepseek_key_file", ""); placeholder: "Key 文件路径，例如 ~/.config/deepseek.key"; onEditingFinished: sec.s.put("providers.aiquota.deepseek_key_file", text === "" ? null : text) }
        }
        SetHint { text: "Key 只从这个文件读取，不写进设置。" }
    }
    SetCard {
        visible: sec.open === "local"
        enabled: sec.on
        SetControlRow {
            title: "Claude"
            SetField { width: 300; text: sec.s.val("providers.aiquota.claude_dir", ""); placeholder: "~/.claude"; onEditingFinished: sec.s.put("providers.aiquota.claude_dir", text === "" ? null : text) }
        }
        SetControlRow {
            title: "Codex"
            SetField { width: 300; text: sec.s.val("providers.aiquota.codex_dir", ""); placeholder: "~/.codex"; onEditingFinished: sec.s.put("providers.aiquota.codex_dir", text === "" ? null : text) }
        }
        SetHint { text: "留空时使用默认目录。" }
    }
}
