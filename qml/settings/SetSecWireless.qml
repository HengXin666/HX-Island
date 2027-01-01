// 无线设备 (daozai src/extras.rs:3550-3575). 电量提醒 → providers.osd.power; the rest in general.show_wireless / wireless.*.
import QtQuick

SetSection {
    id: sec
    readonly property bool on: sec.s.moduleOn("wireless")
    readonly property bool shown: sec.s.val("general.show_wireless", true)
    SetFeatureHeader { icon: "wireless"; name: "无线设备"; description: "查看蓝牙电量和 2.4G 接收器状态"; on: sec.on; onOpen: sec.s.openPage("wireless"); onEnable: sec.s.setModule("wireless", true) }
    SetLabel { text: "岛上常驻"; enabled: sec.on }
    SetCard {
        enabled: sec.on
        SetRow { title: "无线设备电量"; description: "收起时显示耳机、鼠标等设备的电量，最多两台。台式机也可用"; checked: sec.shown; onToggled: v => sec.s.put("general.show_wireless", v) }
        SetSeparator { visible: sec.shown }
        SetControlRow {
            visible: sec.shown
            title: "常驻样式"
            SetSegmented { itemWidth: 64; value: sec.s.val("wireless.style", "ring_text"); options: [{ value: "ring_text", label: "环 + 读数" }, { value: "ring", label: "只显示环" }]; onPicked: v => sec.s.put("wireless.style", v) }
        }
        SetHint { visible: sec.shown; text: sec.s.val("wireless.style", "ring_text") === "ring" ? "只显示电量环" : "显示电量环和读数" }
        SetSeparator { visible: sec.shown }
        SetControlRow {
            visible: sec.shown
            title: "常驻设备"
            SetSegmented { itemWidth: 64; value: sec.s.val("wireless.pick", "auto"); options: [{ value: "auto", label: "自动" }, { value: "custom", label: "自定义" }]; onPicked: v => sec.s.put("wireless.pick", v) }
        }
        SetHint { visible: sec.shown; text: "自动挑电量最低的设备常驻" }
    }
    SetLabel { text: "电量提醒"; enabled: sec.on }
    SetCard {
        enabled: sec.on
        SetRow { title: "岛上提示"; description: "接上电源、充满或电量偏低时提醒"; checked: sec.s.val("providers.osd.power", true); onToggled: v => sec.s.put("providers.osd.power", v) }
    }
}
