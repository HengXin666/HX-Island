// 页面管理: which of the island's pages exist and in what order (pages.enabled / pages.order → hub.pagesEnabled /
// pagesOrder, PageRegistry), and the idle strip: which status items show (general.show_* → IslandSurface showItem)
// and their order (general.resident_order → ResidentBar). A page turned off leaves the pager, its settings section
// and, for 置物架, its provider and the file drop zone (Config::enabled, IslandSurface dropZone).
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import HxUi

Page {
    id: pg
    required property var s
    title: "页面管理"
    subtitle: "关掉的页面不再运行、不占位置，数据保留"
    readonly property var catalog: [
        { key: "hx-apps", name: "HX 应用", text: "正在运行的 HX 应用（HX-Pxy、HX-Top…）", icon: "app-window" },
        { key: "music", name: "音乐", text: "播放控制与氛围光", icon: "music" },
        { key: "focus", name: "专注", text: "番茄钟与休息计时", icon: "timer" },
        { key: "health", name: "健康", text: "喝水与久坐提醒", icon: "heart" },
        { key: "shelf", name: "置物架", text: "拖到岛上的文件与剪贴板记录", icon: "package" },
        { key: "tasks", name: "待办", text: "任务清单与到期提醒", icon: "list" },
        { key: "mail", name: "通知", text: "通知与验证码", icon: "inbox" },
        { key: "quota", name: "AI 额度", text: "Agent 剩余额度", icon: "gauge" },
        { key: "calendar", name: "日程", text: "月历与会议提醒", icon: "calendar" },
        { key: "weather", name: "天气", text: "当地天气与七日预报", icon: "cloud-sun" },
        { key: "time-island", name: "时光岛", text: "拖动时间轴，查看天气与安排", icon: "clock" },
        { key: "performance", name: "系统性能", text: "处理器、显卡、内存、网络与磁盘", icon: "cpu" },
        { key: "wireless", name: "无线设备", text: "蓝牙设备连接状态与电量", icon: "bluetooth" }]
    readonly property var rows: {
        const order = pg.s.val("pages.order", [])
        const keys = catalog.map(p => p.key)
        return catalog.slice().sort((a, b) => {
            const ia = order.indexOf(a.key), ib = order.indexOf(b.key)
            return (ia < 0 ? 100 + keys.indexOf(a.key) : ia) - (ib < 0 ? 100 + keys.indexOf(b.key) : ib)
        })
    }
    readonly property int onCount: rows.filter(p => pg.s.moduleOn(p.key)).length
    function movePage(i, d) {
        const list = rows.map(p => p.key)
        const j = i + d
        if (j < 0 || j >= list.length) return
        const t = list[i]; list[i] = list[j]; list[j] = t
        pg.s.put("pages.order", list)
    }
    // daozai src/bar_layout.rs:22 DEFAULT_ORDER without 吉祥物 (BASELINE §5); music / focus show while they run
    readonly property var residentDefault: ["battery", "clock", "weather", "quota", "music", "focus", "performance", "wireless"]
    readonly property var residentNames: ({ battery: "电脑电量", clock: "时间", weather: "天气", quota: "AI 额度", music: "音乐",
                                            focus: "专注", performance: "系统性能", wireless: "无线设备电量" })
    // the switch for an item, and the page it needs (off: the item is not offered at all)
    readonly property var residentKeys: ({ battery: ["show_battery", ""], clock: ["show_clock", ""], weather: ["show_weather", "weather"],
                                           quota: ["show_quota", "quota"], performance: ["show_performance", "performance"],
                                           wireless: ["show_wireless", "wireless"], music: ["", "music"], focus: ["", "focus"] })
    readonly property var residentOrder: {
        const saved = (pg.s.val("general.resident_order", []) || []).filter(k => residentDefault.indexOf(k) >= 0)
        return saved.concat(residentDefault.filter(k => saved.indexOf(k) < 0))
    }
    readonly property var residentShown: residentOrder.filter(k => residentKeys[k][1] === "" || pg.s.moduleOn(residentKeys[k][1]))
    function moveResident(k, d) {
        const list = residentOrder.slice()
        const vis = residentShown
        const vi = vis.indexOf(k), vj = vi + d
        if (vj < 0 || vj >= vis.length) return
        const i = list.indexOf(k), j = list.indexOf(vis[vj])
        list[i] = vis[vj]; list[j] = k
        pg.s.put("general.resident_order", list)
    }

    SettingsGroup {
        title: "功能页面"
        description: "开关决定岛上有没有这一页；箭头调整顺序。至少保留一页。"
        Repeater {
            model: pg.rows
            SettingRow {
                id: prow
                required property var modelData
                required property int index
                readonly property bool on: pg.s.moduleOn(modelData.key)
                iconName: modelData.icon
                title: modelData.name
                text: modelData.text
                IconButton { iconName: "chevron-up"; size: Theme.controlHeightSm; tip: "上移"; enabled: prow.index > 0; onClicked: pg.movePage(prow.index, -1) }
                IconButton { iconName: "chevron-down"; size: Theme.controlHeightSm; tip: "下移"; enabled: prow.index < pg.rows.length - 1; onClicked: pg.movePage(prow.index, 1) }
                ToggleSwitch {
                    objectName: "page-" + prow.modelData.key
                    checked: prow.on
                    enabled: !prow.on || pg.onCount > 1
                    Accessible.name: prow.modelData.name
                    onToggled: pg.s.setModule(prow.modelData.key, checked)
                }
            }
        }
    }
    SettingsGroup {
        title: "收起时显示"
        description: "岛收起时常驻的状态项和它们的顺序；所属页面关掉时不再列出。"
        Repeater {
            model: pg.residentShown
            SettingRow {
                id: rrow
                required property string modelData
                required property int index
                readonly property string key: pg.residentKeys[modelData][0]
                title: pg.residentNames[modelData]
                text: key === "" ? "运行时自动显示" : ""
                IconButton { iconName: "chevron-up"; size: Theme.controlHeightSm; tip: "上移"; enabled: rrow.index > 0; onClicked: pg.moveResident(rrow.modelData, -1) }
                IconButton { iconName: "chevron-down"; size: Theme.controlHeightSm; tip: "下移"; enabled: rrow.index < pg.residentShown.length - 1; onClicked: pg.moveResident(rrow.modelData, 1) }
                ToggleSwitch {
                    visible: rrow.key !== ""
                    checked: rrow.key === "" || pg.s.val("general." + rrow.key, true)
                    Accessible.name: rrow.title
                    onToggled: pg.s.put("general." + rrow.key, checked)
                }
            }
        }
        SettingRow {
            title: "恢复默认顺序"
            Button { size: "sm"; kind: "ghost"; text: "恢复"; enabled: (pg.s.val("general.resident_order", []) || []).length > 0; onClicked: pg.s.put("general.resident_order", null) }
        }
    }
}
