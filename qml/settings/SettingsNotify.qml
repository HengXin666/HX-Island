// 消息与提示: banners (notify.enabled → IslandSurface bannerCard; providers.notify.* → NotifyProvider), verification
// codes (providers.notify.otp / otp_hide_s), the short status pills (providers.osd.* → OsdProvider), and 微信与 QQ
// and 消息来源 (messenger.rail / messenger.edge_light / messenger.exclude → IslandSurface prefs: the rail, the edge
// light, the apps the `messengers` provider leaves out).
import QtQuick
import HxUi

Page {
    id: pg
    required property var s
    title: "消息与提示"
    readonly property bool source: pg.s.val("providers.notify.enabled", true)
    readonly property bool osd: pg.s.val("providers.osd.enabled", true)
    SettingsGroup {
        title: "系统通知"
        SettingRow {
            title: "读取系统通知"
            text: { const st = pg.s.controller.notifyState
                    return st === "serving" ? "已接管：岛是系统通知服务" : st === "mirror" ? "镜像中：读取 Plasma 的通知"
                         : st === "none" ? "未连接：没能读到系统通知" : !pg.source ? "已关闭" : "QQ、系统通知和本机接入" }
            ToggleSwitch { checked: pg.source; onToggled: pg.s.put("providers.notify.enabled", checked) }
        }
        SettingRow {
            visible: pg.source
            title: "接管系统通知"; text: "通知服务空闲时由岛来当通知服务（需先在 Plasma 里关掉通知弹窗，否则只做镜像）"
            ToggleSwitch { checked: pg.s.val("providers.notify.takeover", false); onToggled: pg.s.put("providers.notify.takeover", checked) }
        }
        SettingRow {
            visible: pg.source
            title: "显示通知正文"; text: "屏幕共享时建议关闭"
            ToggleSwitch { checked: pg.s.val("providers.notify.show_body", false); onToggled: pg.s.put("providers.notify.show_body", checked) }
        }
    }
    SettingsGroup {
        title: "消息来源"
        SettingRow {
            title: "展开后显示消息栏"; text: "岛展开时在右侧列出每个发通知的应用（微信 / QQ 每个账号各一个），有未读的带红点，新的在上，点图标直达对应窗口"
            ToggleSwitch { objectName: "messengerRailSwitch"; checked: pg.s.val("messenger.rail", true); onToggled: pg.s.put("messenger.rail", checked) }
        }
        SettingRow {
            title: "来消息时岛边亮起"; text: "新消息到达时沿岛的边缘亮一下（微信绿 / QQ 蓝），不读取联系人和聊天正文"
            ToggleSwitch { objectName: "messengerLightSwitch"; checked: pg.s.val("messenger.edge_light", true); onToggled: pg.s.put("messenger.edge_light", checked) }
        }
        SettingRow {
            title: "不显示在消息栏的应用"; text: "桌面文件名或应用名（不分大小写）；默认是电源、网络、更新、KDE 系统通知这类系统提示"
        }
        SetListEditor {
            objectName: "messengerExcludeEditor"
            Layout.fillWidth: true
            Layout.leftMargin: Theme.space4; Layout.rightMargin: Theme.space4; Layout.bottomMargin: Theme.space3
            items: pg.s.val("messenger.exclude", [])
            placeholder: "org.kde.discover.notifier"
            onEdited: list => pg.s.put("messenger.exclude", list)
        }
    }
    SettingsGroup {
        title: "横幅"
        SettingRow {
            title: "弹出横幅"; text: "关闭后通知只进消息页，岛不再下拉横幅"
            ToggleSwitch { checked: pg.s.val("notify.enabled", true); onToggled: pg.s.put("notify.enabled", checked) }
        }
        SettingRow {
            visible: pg.s.val("notify.enabled", true)
            title: "何时弹出"; text: "「仅接管时」避免与 Plasma 的弹窗重复"
            SetChoice { model: ["仅接管时", "总是", "从不"]; values: ["auto", true, false]; value: pg.s.val("providers.notify.banner", "auto"); onPicked: v => pg.s.put("providers.notify.banner", v) }
        }
        SettingRow {
            visible: pg.s.val("notify.enabled", true)
            title: "停留时长"
            SetChoice { model: ["4.5 秒", "8 秒", "12 秒"]; values: [4.5, 8, 12]; value: pg.s.val("providers.notify.banner_s", 4.5); onPicked: v => pg.s.put("providers.notify.banner_s", v) }
        }
        SettingRow {
            title: "勿扰"; text: "只有紧急通知弹出横幅；Plasma 的勿扰也会被遵守"
            ToggleSwitch { checked: pg.s.val("providers.notify.dnd", false); onToggled: pg.s.put("providers.notify.dnd", checked) }
        }
    }
    SettingsGroup {
        title: "验证码"
        SettingRow {
            title: "验证码高亮"; text: "识别到验证码时在岛上放大显示，点击即复制；关闭后按普通通知显示"
            ToggleSwitch { checked: pg.s.val("providers.notify.otp", true); onToggled: pg.s.put("providers.notify.otp", checked) }
        }
        SettingRow {
            visible: pg.s.val("providers.notify.otp", true)
            title: "验证码隐藏"; text: "显示多久后从岛上收起"
            Slider { implicitWidth: 220; from: 10; to: 600; stepSize: 10; showValue: true; suffix: " 秒"; value: pg.s.val("providers.notify.otp_hide_s", 60); onMoved: pg.s.put("providers.notify.otp_hide_s", value) }
        }
    }
    SettingsGroup {
        title: "状态提示"
        SettingRow {
            title: "系统状态"; text: "音量、亮度、键盘锁定等变化时在岛上短暂显示"
            ToggleSwitch { checked: pg.osd; onToggled: pg.s.put("providers.osd.enabled", checked) }
        }
        SettingRow {
            visible: pg.osd
            title: "输入法切换"; text: "切换中英文或输入语言时显示"
            ToggleSwitch { checked: pg.s.val("providers.osd.input_method", true); onToggled: pg.s.put("providers.osd.input_method", checked) }
        }
        SettingRow {
            visible: pg.osd
            title: "蓝牙设备连接"; text: "连接与断开时显示"
            ToggleSwitch { checked: pg.s.val("providers.osd.bluetooth", true); onToggled: pg.s.put("providers.osd.bluetooth", checked) }
        }
        SettingRow {
            visible: pg.osd
            title: "电源"; text: "接上电源、充满或电量偏低时显示"
            ToggleSwitch { checked: pg.s.val("providers.osd.power", true); onToggled: pg.s.put("providers.osd.power", checked) }
        }
    }
}
