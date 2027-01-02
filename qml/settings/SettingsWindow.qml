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

    // 主题 (general.settings_theme): this window only. HxUi's Theme is one singleton shared with the island, so the
    // island's mode is put back when the window closes
    readonly property string themePref: val("general.settings_theme", "system")
    property string shotTheme: "" // settings_window.cpp shoot(): dark / light for the screenshots
    property string islandMode: ""
    Component.onCompleted: { islandMode = Theme.mode; Theme.mode = Qt.binding(() => win.shotTheme || win.themePref) }
    Component.onDestruction: if (islandMode !== "") Theme.mode = islandMode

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

    sidebar: Sidebar {
        appName: "HX-Island"
        appVersion: win.controller.version ? "v" + win.controller.version : ""
        headerButtons: false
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
