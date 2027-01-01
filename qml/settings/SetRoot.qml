// SetRoot: everything inside the settings window, laid out like 岛仔's 「岛仔设置」 (daozai src/extras.rs:3322-3560):
// a 180 wide sidebar (rgb 29,29,32; margin 10×12) with 搜索设置, the 岛仔 group (通用 外观 位置 页面管理), the 功能 group
// in page order and 关于 pinned at the bottom under a thin line; the content (rgb 25,25,27; margin 22×16) shows the
// section title (18) and the section, scrolled, 12 px kept clear for the scroll bar.
//   SetRoot { controller: SettingsController }   (SettingsWindow.qml; the container preview feeds a stub)
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as C
import "island.js" as Island

Rectangle {
    id: root
    required property QtObject controller
    color: SetPal.content
    // ---- config access for the sections: the effective value (file over defaults), written at once ----
    function val(path, fallback) {
        root.controller.revision // re-read on every write
        const v = root.controller.value(path)
        return v === undefined || v === null ? fallback : v
    }
    function put(path, v) { root.controller.setValue(path, v) }
    function putAll(map) { root.controller.setValues(map) }
    // a 岛仔 page (island.js daozaiPages key, or workbench) is on: pages.enabled over 岛仔's defaults
    function moduleOn(key) {
        const e = val("pages.enabled", ({}))
        if (e[key] !== undefined) return !!e[key]
        return key !== "performance" && key !== "workbench"
    }
    function setModule(key, on) {
        const e = Object.assign({}, val("pages.enabled", ({})))
        e[key] = on
        put("pages.enabled", e)
    }
    // jump to a page's section from a 设置 › link
    function go(id) { root.controller.section = id }
    signal openPage(string key) // 打开: show that page on the island (the window closes)

    // settings_groups (extras.rs:2220): [id, name, icon, group heading]; the 功能 rows follow the island's page order
    readonly property var general: [
        { id: "general", name: "通用", icon: "general" }, { id: "appearance", name: "外观", icon: "appearance" },
        { id: "position", name: "位置", icon: "position" }, { id: "pages", name: "页面管理", icon: "pages" }]
    readonly property var features: [
        { id: "music", name: "音乐", icon: "music", keys: ["music"] },
        { id: "focus", name: "专注与健康", icon: "focus", keys: ["focus", "health"] },
        { id: "tasks", name: "待办与置物", icon: "tasks", keys: ["tasks", "shelf"] },
        { id: "notify", name: "消息提醒", icon: "notifications", keys: ["mail"] },
        { id: "mail", name: "邮箱", icon: "mail", keys: ["mail"] },
        { id: "quota", name: "AI 额度", icon: "quota", keys: ["quota"] },
        { id: "calendar", name: "日程", icon: "calendar", keys: ["calendar"] },
        { id: "weather", name: "天气", icon: "weather", keys: ["weather"] },
        { id: "time-island", name: "时光岛", icon: "time-island", keys: ["time-island"] },
        { id: "performance", name: "系统性能", icon: "performance", keys: ["performance"] },
        { id: "wireless", name: "无线设备", icon: "wireless", keys: ["wireless"] }]
    readonly property var about: { "id": "about", "name": "关于", "icon": "about" }
    // the 功能 rows in the island's page order (pages.order), 消息提醒 just before 邮箱 (extras.rs:3421)
    readonly property var featureRows: {
        const order = val("pages.order", [])
        const keys = Island.daozaiPages.map(p => p.key)
        const ranked = keys.slice().sort((a, b) => {
            const ia = order.indexOf(a), ib = order.indexOf(b)
            return (ia < 0 ? 100 + keys.indexOf(a) : ia) - (ib < 0 ? 100 + keys.indexOf(b) : ib)
        })
        const out = []
        for (const k of ranked)
            for (const f of features)
                if (f.keys.indexOf(k) >= 0 && out.indexOf(f) < 0) {
                    if (f.id === "mail" && out.indexOf(features[3]) < 0) out.push(features[3])
                    out.push(f)
                }
        return out
    }
    // older ids (the island's page keys, #71's sections) → the section that holds them
    readonly property var aliases: ({ "health": "focus", "shelf": "tasks", "aiquota": "quota", "providers": "pages",
                                      "workbench": "general", "notifications": "notify" })
    readonly property string section: {
        const s = root.controller.section || "general"
        return aliases[s] || s
    }
    readonly property var current: {
        for (const e of general.concat(features, [about])) if (e.id === section) return e
        return general[0]
    }

    // ---------------- sidebar ----------------
    Rectangle {
        id: side
        width: 180; height: parent.height
        color: SetPal.sidebar
        SetSearchBox { id: search; x: 10; y: 12 + 2; width: 160 }
        // row height: the rows share what is left, 26–32 tall, up to 3 apart (extras.rs:3394-3397)
        readonly property int rows: 4 + root.featureRows.length + 1
        readonly property real per: (side.height - 24 - 2 - 28 - 6 - 3 - 80) / rows
        readonly property real rowH: Math.max(26, Math.min(32, per - 6))
        readonly property real rowGap: Math.max(0, Math.min(3, per - 3 - rowH))
        readonly property real footer: rowH + rowGap + 3 + 17
        component Heading: SetText { px: 11; color: SetPal.sideHeading; width: 160 }
        Flickable {
            id: sideScroll
            x: 10; y: search.y + 28 + 6 + 3
            width: 160
            height: side.height - y - 12 - side.footer
            contentHeight: sideCol.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            C.ScrollBar.vertical: C.ScrollBar { width: 6; policy: C.ScrollBar.AsNeeded }
            Column {
                id: sideCol
                width: 160
                spacing: 3
                Item { width: 1; height: 2 - 3 + 0.01 }
                Heading { text: "岛仔" }
                Item { width: 1; height: 3 - 3 + 0.01 }
                Repeater {
                    model: root.general
                    SetSidebarRow {
                        required property var modelData
                        width: 160; height: side.rowH + side.rowGap
                        icon: modelData.icon; name: modelData.name
                        selected: root.section === modelData.id
                        onClicked: root.go(modelData.id)
                    }
                }
                Item { width: 1; height: 8 - 3 + 0.01 }
                Heading { text: "功能" }
                Item { width: 1; height: 3 - 3 + 0.01 }
                Repeater {
                    model: root.featureRows
                    SetSidebarRow {
                        required property var modelData
                        width: 160; height: side.rowH + side.rowGap
                        icon: modelData.icon; name: modelData.name
                        selected: root.section === modelData.id
                        onClicked: root.go(modelData.id)
                    }
                }
            }
        }
        Rectangle { // the thin line over 关于 (extras.rs:3448)
            x: 14; width: 152; height: 1
            y: sideScroll.y + sideScroll.height + 7
            color: SetPal.sideLine
        }
        SetSidebarRow {
            x: 10; width: 160; height: side.rowH
            y: sideScroll.y + sideScroll.height + 4 + 13
            icon: root.about.icon; name: root.about.name
            selected: root.section === "about"
            onClicked: root.go("about")
        }
    }

    // ---------------- content ----------------
    Item {
        id: body
        x: 180 + 22; y: 16
        width: root.width - 180 - 44
        height: root.height - 32
        SetText { id: title; width: parent.width; px: 18; text: root.current.name }
        Flickable {
            id: scroll
            y: title.height + 6 + 5
            width: parent.width
            height: parent.height - y
            contentHeight: pageLoader.item ? pageLoader.item.implicitHeight + 8 : 0
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            C.ScrollBar.vertical: C.ScrollBar { policy: C.ScrollBar.AsNeeded }
            Loader {
                id: pageLoader
                width: scroll.width - 12
                sourceComponent: ({ "general": secGeneral, "appearance": secAppearance, "position": secPosition, "pages": secPages, "music": secMusic, "focus": secFocus, "tasks": secTasks, "notify": secNotify, "mail": secMail, "quota": secQuota, "calendar": secCalendar, "weather": secWeather, "time-island": secTimeIsland, "performance": secPerformance, "wireless": secWireless, "about": secAbout })[root.current.id] || secGeneral
                onLoaded: scroll.contentY = 0
            }
        }
    }

    Component { id: secGeneral; SetSecGeneral { s: root } }
    Component { id: secAppearance; SetSecAppearance { s: root } }
    Component { id: secPosition; SetSecPosition { s: root } }
    Component { id: secPages; SetSecPages { s: root } }
    Component { id: secMusic; SetSecMusic { s: root } }
    Component { id: secFocus; SetSecFocus { s: root } }
    Component { id: secTasks; SetSecTasks { s: root } }
    Component { id: secNotify; SetSecNotify { s: root } }
    Component { id: secMail; SetSecMail { s: root } }
    Component { id: secQuota; SetSecQuota { s: root } }
    Component { id: secCalendar; SetSecCalendar { s: root } }
    Component { id: secWeather; SetSecWeather { s: root } }
    Component { id: secTimeIsland; SetSecTimeIsland { s: root } }
    Component { id: secPerformance; SetSecPerformance { s: root } }
    Component { id: secWireless; SetSecWireless { s: root } }
    Component { id: secAbout; SetSecAbout { s: root } }
}
