// 通用 (daozai src/extras.rs:3786-4085, the Linux build: no 系统托盘 / 快捷键 / 鼠标穿透 cards). Live here: 主题 (this
// window), 悬停切换页面 (general.hover_switch), HX 应用 (pages.enabled.hx-apps), the clock rows, 开机启动 (systemctl --user), 全屏时隐藏; rows marked 暂未支持 are greyed; the rest is kept in config.json
// under general.* for the island to pick up.
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    SetCard {
        SetControlRow {
            title: "界面语言"
            SetSegmented { itemWidth: 74; value: sec.s.val("general.language", "zh"); options: [{ value: "zh", label: "简体中文" }, { value: "en", label: "English" }]; onPicked: v => sec.s.put("general.language", v) }
        }
    }
    SetLabel { text: "设置页外观" }
    SetCard {
        SetControlRow {
            title: "主题"
            SetSegmented { itemWidth: 58; value: sec.s.val("general.settings_theme", "system"); options: [{ value: "system", label: "跟随系统" }, { value: "light", label: "浅色" }, { value: "dark", label: "深色" }]; onPicked: v => sec.s.put("general.settings_theme", v) }
        }
        SetHint { text: "仅影响设置页，岛的外观保持不变。" }
    }
    SetLabel { text: "时间日期格式" }
    SetCard {
        SetControlRow {
            title: "时区"
            SetCombo { enabled: false; width: 210; value: sec.s.val("general.timezone", ""); options: [{ value: "", label: "跟随系统" }, { value: "Asia/Shanghai", label: "Asia/Shanghai" }, { value: "Asia/Tokyo", label: "Asia/Tokyo" }, { value: "UTC", label: "UTC" }]; onPicked: v => sec.s.put("general.timezone", v === "" ? null : v) }
        }
        SetHint { text: "时区暂未支持，岛上时间跟随系统。农历日期暂未支持。" }
        SetSeparator {}
        SetControlRow {
            title: "时间制式"
            SetSegmented { itemWidth: 62; value: sec.s.val("general.clock_12h", false); options: [{ value: false, label: "24 小时" }, { value: true, label: "12 小时" }]; onPicked: v => sec.s.put("general.clock_12h", v) }
        }
        SetControlRow {
            title: "时段文字"
            SetSegmented { itemWidth: 62; value: sec.s.val("general.period", "none"); options: [{ value: "none", label: "不显示" }, { value: "ampm", label: "上午 / 下午" }, { value: "detail", label: "详细时段" }]; onPicked: v => sec.s.put("general.period", v) }
        }
        SetHint { visible: sec.s.val("general.period", "none") === "detail"; text: "详细时段：凌晨、上午、中午、下午、傍晚、晚上" }
        SetSeparator {}
        SetRow { title: "显示秒数"; description: "时间显示为 14:32:08"; checked: sec.s.val("general.show_seconds", false); onToggled: v => sec.s.put("general.show_seconds", v) }
        SetSeparator {}
        SetControlRow {
            title: "日期常驻"
            SetSegmented { itemWidth: 52; value: sec.s.val("general.resident_date", "off") === "off" ? "off" : "solar"; options: [{ value: "off", label: "关闭" }, { value: "solar", label: "公历" }]; onPicked: v => sec.s.put("general.resident_date", v) }
        }
    }
    SetLabel { text: "启动" }
    SetCard {
        SetRow { title: "开机启动"; description: "登录后由 systemd 用户服务 hx-island.service 启动"; checked: sec.s.val("general.autostart", false); onToggled: v => sec.s.put("general.autostart", v) }
        SetSeparator {}
        SetRow { title: "全屏时隐藏"; description: "全屏隐藏岛仔，健康提醒静默保留"; checked: sec.s.val("general.hide_fullscreen", true); onToggled: v => sec.s.put("general.hide_fullscreen", v) }
        SetSeparator {}
        SetRow { enabled: false; title: "游戏全屏防误触"; description: "暂未支持。识别到同屏全屏游戏时收起岛仔，鼠标经过也不会展开"; checked: sec.s.val("general.game_guard", true); onToggled: v => sec.s.put("general.game_guard", v) }
        SetSeparator {}
        SetRow { enabled: false; title: "在截图和录屏中隐藏岛仔"; description: "桌面上照常显示，支持的截图和录屏工具会略过岛仔。"; checked: false }
        SetText { Layout.fillWidth: true; px: 12; wrapMode: Text.Wrap; color: SetPal.warn; text: "当前系统不支持在截图和录屏中隐藏岛仔。" }
    }
    Item { implicitHeight: 1 }
    SetCard {
        SetControlRow {
            title: "展开方式"
            SetSegmented { itemWidth: 76; value: sec.s.val("general.expand", "hover"); options: [{ value: "hover", label: "悬停" }, { value: "click", label: "点击" }]; onPicked: v => sec.s.put("general.expand", v) }
        }
        SetRow { enabled: false; title: "放宽细线呼出范围"; description: "暂未支持。不用对准细线，悬停等待和普通模式相同。点击仍会穿透。"; checked: sec.s.val("general.wide_strip", false); onToggled: v => sec.s.put("general.wide_strip", v) }
        SetControlRow {
            title: "展开速度"
            SetSegmented { itemWidth: 62; value: sec.s.val("general.expand_speed", "normal"); options: [{ value: "fast", label: "快速" }, { value: "normal", label: "标准" }, { value: "calm", label: "舒缓" }]; onPicked: v => sec.s.put("general.expand_speed", v) }
        }
        SetHint { text: "快速档无需悬停等待，收成细线时也生效。" }
    }
    Item { implicitHeight: 1 }
    SetCard {
        SetRow { title: "悬停切换页面"; description: "在常驻功能或快捷入口上停留约 200 毫秒即可切页。开启点击展开后，收起时仍需点击。"; checked: sec.s.val("general.hover_switch", false); onToggled: v => sec.s.put("general.hover_switch", v) }
    }
    SetLabel { text: "自动避让" }
    SetCard {
        id: avoid
        readonly property bool on: sec.s.val("general.auto_avoid", false)
        SetRow { enabled: false; title: "自动避让"; description: "暂未支持。下列应用遮住岛时，岛会收成细线"; checked: avoid.on; onToggled: v => sec.s.put("general.auto_avoid", v) }
        SetRow { enabled: false; title: "常用浏览器"; description: "暂未支持。前台浏览器窗口遮住岛时避让"; checked: sec.s.val("general.avoid_browsers", true); onToggled: v => sec.s.put("general.avoid_browsers", v) }
        Item {
            Layout.fillWidth: true
            implicitHeight: 30
            opacity: avoid.on ? 1 : 0.45
            SetText { anchors.verticalCenter: parent.verticalCenter; px: 12.5; text: "自定义应用" }
            SetButton { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; flat: true; text: "＋ 添加应用"; enabled: avoid.on }
        }
        SetText { Layout.fillWidth: true; Layout.preferredHeight: 44; verticalAlignment: Text.AlignVCenter; horizontalAlignment: Text.AlignHCenter; px: 11.5; color: SetPal.weak; opacity: avoid.on ? 1 : 0.45; text: "添加需要自动避让的其他应用" }
        SetHint { opacity: 0.45; text: "切换插件浮窗时，宿主窗口仍遮住岛就会继续避让。" }
    }
    SetLabel { text: "HX 应用" }
    SetCard {
        SetRow { title: "HX 应用"; description: "正在运行的 HX 应用（HX-Pxy、HX-Top、HX-IDM…）放在一页"; checked: sec.s.moduleOn("hx-apps"); onToggled: v => sec.s.setModule("hx-apps", v) }
    }
    Item { implicitHeight: 3 }
    SetCard {
        SetAdvanced {
            SetRow { enabled: false; title: "兼容渲染"; description: "暂未支持。出现黑框、闪烁或打开设置后崩溃时开启；切换后重启岛仔生效"; checked: sec.s.val("general.render_compat", false); onToggled: v => sec.s.put("general.render_compat", v) }
        }
    }
}
