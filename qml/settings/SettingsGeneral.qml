// 通用: this window's theme, the idle clock (read by IslandSurface clockOpts through the settings controller), start
// and fullscreen (systemctl --user / ScreenManager), how the island opens (IslandSurface expandSpeed / expandOnClick,
// hub hoverSwitch) and the open island's ‹ › arrows (ExpandedView showArrows).
import QtQuick
import HxUi

Page {
    id: pg
    required property var s
    title: "通用"
    SettingsGroup {
        title: "设置窗口"
        SettingRow {
            title: "主题"; text: "只影响这个窗口，岛保持原样"
            SetChoice { model: ["跟随系统", "浅色", "深色"]; values: ["system", "light", "dark"]; value: pg.s.val("general.settings_theme", "system"); onPicked: v => pg.s.put("general.settings_theme", v) }
        }
    }
    SettingsGroup {
        title: "时间"
        SettingRow {
            title: "时间制式"
            SetChoice { model: ["24 小时", "12 小时"]; values: [false, true]; value: pg.s.val("general.clock_12h", false); onPicked: v => pg.s.put("general.clock_12h", v) }
        }
        SettingRow {
            title: "时段文字"; text: pg.s.val("general.period", "none") === "detail" ? "凌晨、上午、中午、下午、傍晚、晚上" : ""
            SetChoice { model: ["不显示", "上午 / 下午", "详细时段"]; values: ["none", "ampm", "detail"]; value: pg.s.val("general.period", "none"); onPicked: v => pg.s.put("general.period", v) }
        }
        SettingRow {
            title: "显示秒数"; text: "时间显示为 14:32:08"
            ToggleSwitch { checked: pg.s.val("general.show_seconds", false); onToggled: pg.s.put("general.show_seconds", checked) }
        }
        SettingRow {
            title: "日期常驻"; text: "收起时在时间旁显示公历日期"
            ToggleSwitch { checked: pg.s.val("general.resident_date", "off") !== "off"; onToggled: pg.s.put("general.resident_date", checked ? "solar" : "off") }
        }
    }
    SettingsGroup {
        title: "启动与全屏"
        SettingRow {
            title: "开机启动"; text: "登录后由 systemd 用户服务 hx-island.service 启动"
            ToggleSwitch { checked: pg.s.val("general.autostart", false); onToggled: pg.s.put("general.autostart", checked) }
        }
        SettingRow {
            title: "全屏时隐藏"; text: "有窗口全屏时收起岛，健康提醒静默保留"
            ToggleSwitch { checked: pg.s.val("general.hide_fullscreen", true); onToggled: pg.s.put("general.hide_fullscreen", checked) }
        }
    }
    SettingsGroup {
        title: "展开"
        SettingRow {
            title: "展开方式"; text: pg.s.val("general.expand_on_click", false) ? "鼠标停在岛上不会展开，单击才展开" : "鼠标停留片刻即展开，单击也可展开"
            SetChoice { model: ["悬停展开", "点击展开"]; values: [false, true]; value: pg.s.val("general.expand_on_click", false); onPicked: v => pg.s.put("general.expand_on_click", v) }
        }
        SettingRow {
            title: "展开速度"; text: "快速档无需悬停等待"
            SetChoice { model: ["快速", "标准", "舒缓"]; values: ["fast", "normal", "calm"]; value: pg.s.val("general.expand_speed", "normal"); onPicked: v => pg.s.put("general.expand_speed", v) }
        }
        SettingRow {
            title: "悬停切换页面"; text: "展开后在顶栏页面图标上停留约 200 毫秒即切页"
            ToggleSwitch { checked: pg.s.val("general.hover_switch", false); onToggled: pg.s.put("general.hover_switch", checked) }
        }
        SettingRow {
            title: "翻页箭头"; text: "展开后两侧的 ‹ › 按钮；关掉后用滚轮、圆点或顶栏切页"
            ToggleSwitch { checked: pg.s.val("general.page_arrows", true) !== false; onToggled: pg.s.put("general.page_arrows", checked ? null : false) }
        }
    }
}
