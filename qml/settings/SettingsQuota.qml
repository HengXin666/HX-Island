// AI 额度: where AiQuotaProvider reads accounts (providers.aiquota.*; empty = its default path), rebuilt live.
import QtQuick
import HxUi

Page {
    id: pg
    required property var s
    title: "AI 额度"
    subtitle: "启动时和每次展开时更新剩余额度；留空使用默认目录"
    component PathRow: SettingRow {
        id: r
        property string key
        property string hint
        TextField {
            implicitWidth: 300; size: "sm"
            text: pg.s.val(r.key, ""); placeholderText: r.hint
            onEditingFinished: if (text !== pg.s.val(r.key, "")) pg.s.put(r.key, text === "" ? null : text)
        }
    }
    SettingsGroup {
        title: "账号"
        PathRow { title: "DeepSeek"; text: "Key 文件路径"; key: "providers.aiquota.deepseek_key_file"; hint: "~/.config/deepseek.key" }
        PathRow { title: "Claude"; key: "providers.aiquota.claude_dir"; hint: "~/.claude" }
        PathRow { title: "Codex"; key: "providers.aiquota.codex_dir"; hint: "~/.codex" }
    }
    SettingsGroup {
        title: "本机来源"
        SettingRow {
            title: "读取本机来源"; text: "喜鹊的账号额度、CC Switch 当前供应商和 Claude / Codex 指向的中转；密钥只发往配置它的主机"
            ToggleSwitch { checked: pg.s.val("providers.aiquota.local", true) !== false; onToggled: pg.s.put("providers.aiquota.local", checked ? null : false) }
        }
        PathRow { visible: pg.s.val("providers.aiquota.local", true) !== false; title: "喜鹊"; key: "providers.aiquota.magpie_dir"; hint: "~/.config/magpie" }
        PathRow { visible: pg.s.val("providers.aiquota.local", true) !== false; title: "CC Switch"; key: "providers.aiquota.ccswitch_db"; hint: "~/.cc-switch/cc-switch.db" }
    }
}
