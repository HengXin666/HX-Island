// 页面管理 (daozai src/extras.rs:3644-3785): the intro, 岛上显示 (常驻顺序 strip + the status item switches) and 功能页面
// (every 岛仔 page with its description, on / off, 关闭并隐藏 and 设置 ›, drag handles to reorder). pages.enabled and
// pages.order are what the island reads (island.js pageOn / the pager); the status item switches go to general.show_*.
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    // 岛仔's PAGE_NAMES with the descriptions of extras.rs:3680 (HX 应用 in 工作台's slot, first)
    readonly property var catalog: [
        { key: "hx-apps", name: "HX 应用", text: "正在运行的 HX 应用（HX-Pxy、HX-Top…）", section: "general" },
        { key: "music", name: "音乐", text: "播放控制与同步歌词", section: "music" },
        { key: "focus", name: "专注", text: "番茄钟与休息计时", section: "focus" },
        { key: "health", name: "健康", text: "喝水与久坐提醒", section: "focus" },
        { key: "shelf", name: "置物架", text: "临时收纳文件位置", section: "tasks" },
        { key: "tasks", name: "待办", text: "任务清单与到期提醒", section: "tasks" },
        { key: "mail", name: "邮箱", text: "邮件摘要与验证码", section: "mail" },
        { key: "quota", name: "AI 额度", text: "Agent 剩余额度和账号切换", section: "quota" },
        { key: "calendar", name: "日程", text: "月历、邮件邀请与工作日程", section: "calendar" },
        { key: "weather", name: "天气", text: "当地天气与七日预报", section: "weather" },
        { key: "time-island", name: "时光岛", text: "拖动时间轴，查看天气与安排", section: "time-island" },
        { key: "performance", name: "系统性能", text: "处理器、显卡、内存、网络与磁盘", section: "performance" },
        { key: "wireless", name: "无线设备", text: "蓝牙设备连接状态与多来源电量", section: "wireless" }]
    readonly property var rows: {
        const order = sec.s.val("pages.order", [])
        const keys = catalog.map(p => p.key)
        return catalog.slice().sort((a, b) => {
            const ia = order.indexOf(a.key), ib = order.indexOf(b.key)
            return (ia < 0 ? 100 + keys.indexOf(a.key) : ia) - (ib < 0 ? 100 + keys.indexOf(b.key) : ib)
        })
    }
    // the island's page registry (page_registry.h), null in settings screenshots without one
    readonly property var registry: typeof PageRegistry !== "undefined" && PageRegistry ? PageRegistry : null
    readonly property int onCount: rows.filter(p => sec.s.moduleOn(p.key)).length
    function moveRow(from, to) {
        const list = rows.map(p => p.key)
        const [k] = list.splice(from, 1)
        list.splice(to, 0, k)
        sec.s.put("pages.order", list)
    }
    // without PET: 吉祥物 is not done on Linux (BASELINE §5, #54 u1)
    readonly property var residentDefault: ["battery", "clock", "weather", "quota", "music", "focus", "performance", "wireless"] // daozai src/bar_layout.rs:22 DEFAULT_ORDER

    SetText { Layout.fillWidth: true; px: 12; color: SetPal.intro; text: "选择需要的页面和状态组件。" }
    SetLabel { text: "岛上显示" }
    SetCard {
        Item {
            Layout.fillWidth: true
            implicitHeight: 24
            SetText { anchors.verticalCenter: parent.verticalCenter; px: 12.5; text: "常驻顺序" }
            SetButton { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; fixedHeight: 20; px: 12.5; text: "恢复默认"; onClicked: sec.s.put("general.resident_order", null) }
        }
        Item { implicitHeight: 4 }
        SetResidentStrip {
            Layout.fillWidth: true
            order: {
                const saved = (sec.s.val("general.resident_order", []) || []).filter(k => k !== "pet")
                return saved.concat(sec.residentDefault.filter(k => saved.indexOf(k) < 0))
            }
            active: ({ "clock": sec.s.val("general.show_clock", true), "battery": sec.s.val("general.show_battery", true),
                       "weather": sec.s.val("general.show_weather", true) && sec.s.moduleOn("weather"),
                       "wireless": sec.s.val("general.show_wireless", true) && sec.s.moduleOn("wireless"),
                       "performance": sec.s.val("general.show_performance", true) && sec.s.moduleOn("performance"),
                       "quota": sec.s.val("general.show_quota", true) && sec.s.moduleOn("quota"),
                       "music": false, "focus": false })
            onReordered: list => sec.s.put("general.resident_order", list)
        }
        SetHint { text: "灰色图标为暂未显示的组件；位置会保留。" }
        SetSeparator {}
        SetRow { title: "时间"; description: "关闭后仍可在展开顶栏查看"; checked: sec.s.val("general.show_clock", true); onToggled: v => sec.s.put("general.show_clock", v) }
        SetSeparator {}
        SetRow { title: "电脑电量"; description: "显示电脑自带电池的电量，无电池时自动隐藏"; checked: sec.s.val("general.show_battery", true); onToggled: v => sec.s.put("general.show_battery", v) }
        SetSeparator {}
        SetRow { enabled: sec.s.moduleOn("weather"); title: "天气"; description: enabled ? "天气图标和温度，点击打开天气页" : "功能页已关闭"; checked: sec.s.val("general.show_weather", true); onToggled: v => sec.s.put("general.show_weather", v) }
        SetSeparator {}
        SetRow { enabled: sec.s.moduleOn("wireless"); title: "无线设备电量"; description: enabled ? "收起时显示耳机、鼠标等设备的电量，最多两台。台式机也可用" : "功能页已关闭"; checked: sec.s.val("general.show_wireless", true); onToggled: v => sec.s.put("general.show_wireless", v) }
        SetSeparator {}
        SetRow { enabled: sec.s.moduleOn("performance"); title: "系统性能"; description: "点击常驻指标打开性能页"; checked: sec.s.val("general.show_performance", true); onToggled: v => sec.s.put("general.show_performance", v) }
        SetSeparator {}
        SetRow { enabled: sec.s.moduleOn("quota"); title: "AI 额度"; description: enabled ? "在 AI 额度设置中拖动账号可调整显示顺序" : "功能页已关闭"; checked: sec.s.val("general.show_quota", true); onToggled: v => sec.s.put("general.show_quota", v) }
    }
    SetLabel { text: "功能页面" }
    SetCard {
        SetHint { text: "拖动左侧手柄调整岛上顺序。关闭后暂停后台运行，保留已有数据。选择「关闭并隐藏」可从设置左栏收起入口，合并入口需隐藏组内所有功能。" }
        Repeater {
            model: sec.rows
            ColumnLayout {
                id: prow
                required property var modelData
                required property int index
                readonly property bool on: sec.s.moduleOn(modelData.key)
                readonly property bool hidden: sec.s.val("pages.hidden", ({}))[modelData.key] === true
                readonly property bool canDisable: !on || sec.onCount > 1
                // on, but nothing to show yet (PageRegistry, page_registry.h): the island leaves it out until it has data
                readonly property bool empty: on && !!sec.registry && sec.registry.pages.some(p => p.key === modelData.key && !p.hasContent)
                Layout.fillWidth: true
                spacing: 8
                SetSeparator { visible: prow.index > 0 }
                Item {
                    id: line
                    Layout.fillWidth: true
                    implicitHeight: Math.max(40, txt.implicitHeight)
                    Grid { // the drag handle: 2×3 dots r 1.4 (extras.rs:3716)
                        x: 10 - 4.4; anchors.verticalCenter: parent.verticalCenter
                        columns: 2; columnSpacing: 3.2; rowSpacing: 3.2
                        Repeater { model: 6; Rectangle { width: 2.8; height: 2.8; radius: 1.4; color: SetPal.handleDot } }
                    }
                    Item {
                        width: 20; height: parent.height
                        HoverHandler { cursorShape: Qt.OpenHandCursor }
                        DragHandler {
                            target: null; xAxis.enabled: false
                            onActiveChanged: if (!active) {
                                const to = Math.max(0, Math.min(sec.rows.length - 1, prow.index + Math.round(translation.y / 62)))
                                if (to !== prow.index) sec.moveRow(prow.index, to)
                            }
                        }
                    }
                    Column {
                        id: txt
                        x: 28; anchors.verticalCenter: parent.verticalCenter
                        width: line.width - x - 58 - 34 - 92 - 3 * 8 - 4
                        spacing: 2
                        opacity: prow.empty ? 0.45 : 1
                        SetText { width: parent.width; px: 13; text: prow.modelData.name }
                        SetText { width: parent.width; px: 11.5; color: SetPal.rowDesc; wrapMode: Text.Wrap
                                  text: prow.empty ? "暂无数据，有数据时自动显示" : prow.modelData.text }
                    }
                    SetSwitch {
                        x: txt.x + txt.width + 8; anchors.verticalCenter: parent.verticalCenter
                        checked: prow.on; enabled: prow.canDisable
                        onToggled: v => sec.s.setModule(prow.modelData.key, v)
                    }
                    SetButton { // 关闭并隐藏 / 隐藏入口 / 显示入口 (extras.rs:1648)
                        x: txt.x + txt.width + 8 + 34 + 8; width: 92; fixedHeight: 26; anchors.verticalCenter: parent.verticalCenter
                        flat: true; px: 12; enabled: prow.canDisable
                        text: prow.hidden ? "显示入口" : prow.on ? "关闭并隐藏" : "隐藏入口"
                        onClicked: {
                            const h = Object.assign({}, sec.s.val("pages.hidden", ({})))
                            h[prow.modelData.key] = !prow.hidden
                            if (prow.on && !prow.hidden) {
                                const e = Object.assign({}, sec.s.val("pages.enabled", ({})))
                                e[prow.modelData.key] = false
                                sec.s.putAll({ "pages.hidden": h, "pages.enabled": e })
                            } else {
                                sec.s.put("pages.hidden", h)
                            }
                        }
                    }
                    SetButton {
                        anchors.right: parent.right; width: 58; fixedHeight: 26; anchors.verticalCenter: parent.verticalCenter
                        flat: true; px: 12; text: "设置 ›"
                        onClicked: sec.s.go(prow.modelData.section)
                    }
                }
            }
        }
        SetText { visible: sec.onCount === 1; Layout.fillWidth: true; px: 11; color: SetPal.intro; text: "至少保留一个页面。" }
    }
}
