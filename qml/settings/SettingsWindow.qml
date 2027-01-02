// SettingsWindow: HX-Island's settings, an HX-UI-Qt AppWindow (title bar, Sidebar, one Page per section in a PageHost).
// The island keeps 岛仔's look; this window is HX-UI-Qt's modern UI. Every control writes its key to config.json at
// once through SettingsController; the island watches the file and applies it live (no 保存 button). Only controls
// that change the island are here (docs/settings-audit.md lists each one with who reads it and its test).
// A feature's section shows only while its page is on (页面管理): a page that is off costs nothing and clutters nothing.
//   SettingsWindow { controller: SettingsController }   (made by src/ui/settings_window.cpp, one at a time)
pragma ComponentBehavior: Bound
import QtQuick
import HxUi

AppWindow {
    id: win
    objectName: "settingsWindow"
    required property QtObject controller
    width: 860
    height: 620
    minimumWidth: 680
    minimumHeight: 480
    title: "HX-Island 设置"
    titleText: current.name

    // ---- config access for the pages: the effective value (file over defaults), written at once ----
    function val(path, fallback) {
        win.controller.revision // re-read on every write
        const v = win.controller.value(path)
        return v === undefined || v === null ? fallback : v
    }
    function put(path, v) { win.controller.setValue(path, v) }
    function putAll(map) { win.controller.setValues(map) }
    // pages that are off until turned on (page_registry.cpp daozaiPages defaultOn, island.js off)
    readonly property var offByDefault: ["performance", "shelf"]
    function moduleOn(key) {
        const e = val("pages.enabled", ({}))
        if (e[key] !== undefined) return !!e[key]
        return offByDefault.indexOf(key) < 0
    }
    function setModule(key, on) {
        const e = Object.assign({}, val("pages.enabled", ({})))
        e[key] = on
        put("pages.enabled", e)
    }
    function go(id) { win.controller.section = id }
    function openPage(key) { win.controller.openPage(key); win.close() }

    // 主题 (general.settings_theme): this window only. It runs in a QML engine of its own (settings_window.cpp), so
    // this Theme is not the island's: setting its mode never restyles the island
    readonly property string themePref: val("general.settings_theme", "system")
    property string shotTheme: "" // settings_window.cpp shoot(): dark / light for the screenshots
    Binding { target: Theme; property: "mode"; value: win.shotTheme || win.themePref }

    // [id, name, icon, the page key that must be on (empty: always there)]
    readonly property var sections: [
        { id: "general", name: "通用", icon: "settings", page: "" },
        { id: "appearance", name: "外观与位置", icon: "palette", page: "" },
        { id: "pages", name: "页面管理", icon: "layout-grid", page: "" },
        { id: "notify", name: "消息与提示", icon: "bell", page: "" },
        { id: "music", name: "音乐", icon: "music", page: "music" },
        { id: "focus", name: "专注与健康", icon: "timer", page: "focus|health" },
        { id: "shelf", name: "置物架", icon: "package", page: "shelf" },
        { id: "quota", name: "AI 额度", icon: "gauge", page: "quota" },
        { id: "calendar", name: "日程", icon: "calendar", page: "calendar" },
        { id: "weather", name: "天气", icon: "cloud-sun", page: "weather" },
        { id: "about", name: "关于", icon: "info", page: "" }]
    function shown(s) { return s.page === "" || s.page.split("|").some(k => win.moduleOn(k)) }
    readonly property var visibleSections: sections.filter(s => shown(s))
    // older ids (the island's page keys, earlier sections, --settings arguments) → the section that holds them
    readonly property var aliases: ({ "health": "focus", "tasks": "pages", "aiquota": "quota", "providers": "pages",
                                      "hx-apps": "pages", "notifications": "notify", "mail": "notify", "position": "appearance",
                                      "performance": "pages", "wireless": "pages", "time-island": "pages" })
    readonly property var current: {
        const want = aliases[win.controller.section] || win.controller.section || "general"
        return visibleSections.find(s => s.id === want) || visibleSections[0]
    }

    // 搜索设置: every row by its title and a few words it answers to; a pick opens its section (the section of a page
    // that is off is not offered)
    readonly property var searchIndex: [
        ["general", "主题", "深色 浅色 外观 窗口"], ["general", "时间制式", "12 24 小时 时钟"], ["general", "时段文字", "上午 下午 时钟"],
        ["general", "显示秒数", "秒 时钟"], ["general", "日期常驻", "日期 公历 时钟"], ["general", "开机启动", "自启 登录"],
        ["general", "全屏时隐藏", "全屏 游戏 视频"], ["general", "展开方式", "点击 悬停 鼠标 hover"], ["general", "展开速度", "动画 速度 快 慢"],
        ["general", "悬停切换页面", "hover 切页"], ["general", "翻页箭头", "箭头 切页 按钮"],
        ["appearance", "形状", "刘海 胶囊"], ["appearance", "不透明度", "透明 颜色 黑色"], ["appearance", "显示屏", "屏幕 主屏 多屏 位置"],
        ["pages", "页面开关", "页面 关闭 隐藏"], ["pages", "页面顺序", "排序 顺序"], ["pages", "收起时显示", "常驻 时间 电量 天气 额度 性能 无线"],
        ["pages", "收起时顺序", "常驻 顺序 排序"],
        ["notify", "读取系统通知", "通知"], ["notify", "接管系统通知", "通知 横幅"], ["notify", "弹出横幅", "横幅 通知"], ["notify", "停留时长", "横幅 秒"],
        ["notify", "勿扰", "免打扰"], ["notify", "验证码", "otp 短信 邮件"], ["notify", "系统状态", "音量 亮度 大写 输入法 蓝牙 电源 osd"],
        ["notify", "微信与 QQ", "消息 账号栏 亮起 红点"],
        ["music", "音乐氛围光", "氛围 光 频谱 颜色 强度"], ["focus", "专注时长", "番茄 休息"], ["focus", "喝水提醒", "喝水 健康"],
        ["focus", "久坐提醒", "久坐 午休"], ["shelf", "记录剪贴板", "剪贴板 置物架"], ["quota", "AI 额度", "deepseek claude codex 额度"],
        ["calendar", "日程", "会议 caldav ics 日历"], ["weather", "城市", "天气 定位 城市"], ["about", "关于", "版本 更新"]]
    function searchHits(q) {
        q = (q || "").trim().toLowerCase()
        if (q === "")
            return []
        return searchIndex.filter(r => visibleSections.some(v => v.id === r[0])
                                       && (r[1] + " " + r[2]).toLowerCase().indexOf(q) >= 0)
                          .slice(0, 8).map(r => sections.find(v => v.id === r[0]).name + " › " + r[1])
    }
    function goSearch(text) {
        const name = text.split(" › ")[0]
        const sec = sections.find(v => v.name === name)
        if (sec)
            go(sec.id)
    }

    sidebar: Sidebar {
        appName: "HX-Island"
        appVersion: win.controller.version ? "v" + win.controller.version : ""
        headerButtons: false
        SearchField {
            id: search
            objectName: "settingsSearch"
            width: parent ? parent.width : implicitWidth
            size: "sm"
            placeholderText: "搜索设置"
            suggestions: win.searchHits(text)
            onSuggestionPicked: t => { win.goSearch(t); search.text = "" }
            onAccepted: { const h = win.searchHits(text); if (h.length) { win.goSearch(h[0]); search.text = "" } }
        }
        SidebarSection { text: "岛" }
        Repeater {
            model: win.visibleSections.filter(s => s.page === "" && s.id !== "about")
            SidebarItem {
                required property var modelData
                text: modelData.name; iconName: modelData.icon
                selected: win.current.id === modelData.id
                onClicked: win.go(modelData.id)
            }
        }
        SidebarSection { text: "功能"; visible: feat.count > 0 }
        Repeater {
            id: feat
            model: win.visibleSections.filter(s => s.page !== "")
            SidebarItem {
                required property var modelData
                text: modelData.name; iconName: modelData.icon
                selected: win.current.id === modelData.id
                onClicked: win.go(modelData.id)
            }
        }
        footer: [ SidebarItem {
            text: "关于"; iconName: "info"
            selected: win.current.id === "about"
            onClicked: win.go("about")
        } ]
    }

    PageHost {
        id: host
        anchors.fill: parent
        asynchronous: win.shotTheme === ""
        order: win.sections.map(s => s.id)
        current: win.current.id
        pages: ({ "general": pGeneral, "appearance": pAppearance, "pages": pPages, "notify": pNotify, "music": pMusic,
                  "focus": pFocus, "shelf": pShelf, "quota": pQuota, "calendar": pCalendar, "weather": pWeather,
                  "about": pAbout })
    }
    Component { id: pGeneral; SettingsGeneral { s: win } }
    Component { id: pAppearance; SettingsAppearance { s: win } }
    Component { id: pPages; SettingsPages { s: win } }
    Component { id: pNotify; SettingsNotify { s: win } }
    Component { id: pMusic; SettingsMusic { s: win } }
    Component { id: pFocus; SettingsFocus { s: win } }
    Component { id: pShelf; SettingsShelf { s: win } }
    Component { id: pQuota; SettingsQuota { s: win } }
    Component { id: pCalendar; SettingsCalendar { s: win } }
    Component { id: pWeather; SettingsWeather { s: win } }
    Component { id: pAbout; SettingsAbout { s: win } }
}
