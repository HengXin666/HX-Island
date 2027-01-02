// 位置 (daozai src/extras.rs:4181-4300). HX-Island docks at the top only (BASELINE §5): 停靠 shows 顶部 alone.
// Live: 显示屏 (position.display "" = the focused window's screen, "primary" = always the primary; ScreenManager).
// Greyed 暂未支持 (#119): 水平位置 (the layer surface is anchored top-centre) and 顶栏适配 / 显示方式 (placement is read
// once from hx-island.conf [island] placement=panel|below); their position.* keys are kept.
import QtQuick

SetSection {
    id: sec
    readonly property real offset: sec.s.val("position.offset", 0)
    SetCard {
        SetControlRow {
            title: "显示屏"
            SetCombo { width: 300; value: sec.s.val("position.display", "") === "primary" ? "primary" : ""; options: [{ value: "", label: "跟随当前窗口所在屏幕" }, { value: "primary", label: "固定在主屏" }]; onPicked: v => sec.s.put("position.display", v === "" ? null : v) }
        }
        SetSeparator {}
        SetControlRow {
            title: "停靠"
            SetSegmented { itemWidth: 52; value: "top"; options: [{ value: "top", label: "顶部" }] }
        }
        SetControlRow {
            enabled: false
            title: "水平位置"
            SetButton { text: "←"; px: 16; minWidth: 36; onClicked: sec.s.put("position.offset", Math.max(-100, sec.offset - 5)) }
            SetSlider { railWidth: 150; from: -100; to: 100; step: 1; value: sec.offset; onMoved: v => sec.s.put("position.offset", v) }
            SetButton { text: "→"; px: 16; minWidth: 36; onClicked: sec.s.put("position.offset", Math.min(100, sec.offset + 5)) }
            SetButton { text: "恢复居中"; enabled: sec.offset !== 0; onClicked: sec.s.put("position.offset", null) }
        }
        SetHint { text: "水平位置暂未支持：岛总是居中。" }
        SetSeparator {}
        SetRow { enabled: false; title: "顶栏适配"; description: "暂未支持。顶部有菜单栏或任务栏时使用"; checked: sec.s.val("position.panel_fit", true); onToggled: v => sec.s.put("position.panel_fit", v) }
        SetControlRow {
            title: "显示方式"
            enabled: false
            SetSegmented { itemWidth: 86; value: sec.s.val("position.panel_mode", "avoid"); options: [{ value: "avoid", label: "避开顶栏" }, { value: "above", label: "岛仔置顶" }]; onPicked: v => sec.s.put("position.panel_mode", v) }
        }
        SetHint { text: "顶栏适配暂未支持在这里切换：目前由 ~/.config/HXLoLi/hx-island.conf 的 [island] placement=panel|below 决定，改后重启岛生效。" }
    }
}
