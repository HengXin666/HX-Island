// 外观与位置: the island's shape (Config::islandShape → hub.islandShape), which screen it sits on
// (position.display → ScreenManager) and the left rail beside the open island (left_rail.mode / left_rail.widgets →
// IslandSurface prefs: LeftRail, the message rail's mirror).
pragma ComponentBehavior: Bound
import QtQuick
import HxUi

Page {
    id: pg
    required property var s
    title: "外观与位置"
    // 左侧栏 › 数据小组件: the tiles on, in their order (left_rail.widgets), then the ones off
    readonly property var widgetCatalog: [
        { key: "cpu", name: "CPU / 内存", text: "处理器与内存占用" },
        { key: "net", name: "网速", text: "下载与上传速度" },
        { key: "battery", name: "电量", text: "电池电量与充电状态" },
        { key: "weather", name: "天气", text: "当前温度" },
        { key: "agenda", name: "下一个日程", text: "今天接下来的日程或待办" },
        { key: "quota", name: "额度", text: "AI 剩余额度" }]
    readonly property string railMode: pg.s.val("left_rail.mode", "switcher")
    readonly property var widgetsOn: (pg.s.val("left_rail.widgets", ["cpu", "net", "battery"]) || []).filter(k => widgetCatalog.some(w => w.key === k))
    readonly property var widgetRows: widgetsOn.concat(widgetCatalog.map(w => w.key).filter(k => widgetsOn.indexOf(k) < 0))
    function setWidget(k, on) {
        const l = widgetsOn.filter(x => x !== k)
        pg.s.put("left_rail.widgets", on ? widgetsOn.concat(widgetsOn.indexOf(k) < 0 ? [k] : []) : l)
    }
    function moveWidget(k, d) {
        const l = widgetsOn.slice(), i = l.indexOf(k), j = i + d
        if (i < 0 || j < 0 || j >= l.length) return
        l[i] = l[j]; l[j] = k
        pg.s.put("left_rail.widgets", l)
    }
    SettingsGroup {
        title: "岛体"
        SettingRow {
            title: "形状"
            text: pg.s.val("appearance.shape", "notch") === "notch" ? "贴着屏幕顶边，两侧向外柔和过渡，像屏幕刘海" : "与顶边留出间隙，四角圆润，像一颗悬浮的胶囊"
            SetChoice { model: ["刘海", "胶囊"]; values: ["notch", "capsule"]; value: pg.s.val("appearance.shape", "notch"); onPicked: v => pg.s.put("appearance.shape", v) }
        }
    }
    SettingsGroup {
        title: "位置"
        SettingRow {
            title: "显示屏"
            SetChoice { model: ["跟随当前窗口", "固定在主屏"]; values: ["", "primary"]; value: pg.s.val("position.display", "") === "primary" ? "primary" : ""; onPicked: v => pg.s.put("position.display", v === "" ? null : v) }
        }
    }
    SettingsGroup {
        title: "左侧栏"
        description: "岛展开时在左侧显示的竖栏，和右侧的消息栏对称。"
        SettingRow {
            title: "显示内容"
            text: pg.railMode === "widgets" ? "你挑选的数据小组件，按下面的顺序" : pg.railMode === "off" ? "不显示左侧栏"
                  : "正在运行的窗口，前台窗口高亮，点击切换过去"
            SetChoice {
                objectName: "leftRailMode"
                model: ["运行中的程序", "数据小组件", "关闭"]; values: ["switcher", "widgets", "off"]
                value: pg.railMode
                onPicked: v => pg.s.put("left_rail.mode", v)
            }
        }
        Repeater {
            model: pg.railMode === "widgets" ? pg.widgetRows : []
            SettingRow {
                id: wrow
                required property string modelData
                required property int index
                readonly property var info: pg.widgetCatalog.find(w => w.key === modelData)
                readonly property bool on: pg.widgetsOn.indexOf(modelData) >= 0
                title: info ? info.name : modelData
                text: info ? info.text : ""
                IconButton { iconName: "chevron-up"; size: Theme.controlHeightSm; tip: "上移"; enabled: wrow.on && wrow.index > 0; onClicked: pg.moveWidget(wrow.modelData, -1) }
                IconButton { iconName: "chevron-down"; size: Theme.controlHeightSm; tip: "下移"; enabled: wrow.on && wrow.index < pg.widgetsOn.length - 1; onClicked: pg.moveWidget(wrow.modelData, 1) }
                ToggleSwitch {
                    objectName: "leftRailWidget-" + wrow.modelData
                    checked: wrow.on
                    Accessible.name: wrow.title
                    onToggled: pg.setWidget(wrow.modelData, checked)
                }
            }
        }
    }
}
