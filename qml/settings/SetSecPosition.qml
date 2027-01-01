// 位置 (daozai src/extras.rs:4181-4300). HX-Island docks at the top only (BASELINE §5): 停靠 shows 顶部 alone;
// 显示屏, 水平位置 and 顶栏适配 are kept in position.* for the frame lane.
import QtQuick

SetSection {
    id: sec
    readonly property real offset: sec.s.val("position.offset", 0)
    SetCard {
        SetControlRow {
            title: "显示屏"
            SetCombo { width: 300; value: sec.s.val("position.display", ""); options: [{ value: "", label: "跟随主屏" }, { value: "cursor", label: "跟随鼠标" }]; onPicked: v => sec.s.put("position.display", v === "" ? null : v) }
        }
        SetSeparator {}
        SetControlRow {
            title: "停靠"
            SetSegmented { itemWidth: 52; value: "top"; options: [{ value: "top", label: "顶部" }] }
        }
        SetControlRow {
            title: "水平位置"
            SetButton { text: "←"; px: 16; minWidth: 36; onClicked: sec.s.put("position.offset", Math.max(-100, sec.offset - 5)) }
            SetSlider { railWidth: 150; from: -100; to: 100; step: 1; value: sec.offset; onMoved: v => sec.s.put("position.offset", v) }
            SetButton { text: "→"; px: 16; minWidth: 36; onClicked: sec.s.put("position.offset", Math.min(100, sec.offset + 5)) }
            SetButton { text: "恢复居中"; enabled: sec.offset !== 0; onClicked: sec.s.put("position.offset", null) }
        }
        SetHint { text: (sec.offset === 0 ? "当前：居中。" : "当前：" + (sec.offset < 0 ? "偏左 " : "偏右 ") + Math.abs(sec.offset) + "%。") + "也可以展开后按住日期时间直接拖动。" }
        SetSeparator {}
        SetRow { title: "顶栏适配"; description: "顶部有菜单栏或任务栏时使用"; checked: sec.s.val("position.panel_fit", true); onToggled: v => sec.s.put("position.panel_fit", v) }
        SetControlRow {
            title: "显示方式"
            enabled: sec.s.val("position.panel_fit", true)
            SetSegmented { itemWidth: 86; value: sec.s.val("position.panel_mode", "avoid"); options: [{ value: "avoid", label: "避开顶栏" }, { value: "above", label: "岛仔置顶" }]; onPicked: v => sec.s.put("position.panel_mode", v) }
        }
        SetHint { text: "未检测到顶栏；没有向系统登记的顶栏可尝试“岛仔置顶”。" }
    }
}
