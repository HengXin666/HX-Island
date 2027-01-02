// 系统性能 (daozai src/extras.rs tab 15, performance_settings). HX-Island's 系统性能 page is off by default like 岛仔's.
// Live: 显示在岛上 (general.show_performance, read by IslandSurface's resident bar). Greyed 暂未支持 (#119): 温度
// (the top provider reads no hwmon), 常驻样式 (the bar always draws CPU + 内存), 展开页 (the page always opens on 总览);
// their performance.* keys are kept.
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    readonly property bool on: sec.s.moduleOn("performance")
    readonly property string style: sec.s.val("performance.bar", "rings")
    SetFeatureHeader { icon: "performance"; name: "系统性能"; description: "查看硬件负载和实时吞吐量"; on: sec.on; onOpen: sec.s.openPage("performance"); onEnable: sec.s.setModule("performance", true) }
    SetCard {
        enabled: sec.on
        SetRow { enabled: false; title: "温度监测"; description: "暂未支持：岛上还不读 hwmon / lm-sensors 温度。"; checked: sec.s.val("performance.temperature", false); onToggled: v => sec.s.put("performance.temperature", v) }
    }
    SetLabel { text: "常驻显示"; enabled: sec.on }
    SetCard {
        enabled: sec.on
        SetRow { title: "显示在岛上"; description: "点击指标可展开系统性能"; checked: sec.s.val("general.show_performance", true); onToggled: v => sec.s.put("general.show_performance", v) }
        SetSeparator {}
        Repeater {
            model: [{ v: "free", name: "自由搭配", text: "自选指标和顺序" }, { v: "rings", name: "三联环", text: "CPU、显卡、内存" },
                    { v: "cores", name: "核心点阵", text: "每个逻辑处理器一列灯" }, { v: "pulse", name: "CPU 脉冲", text: "占用率与负载曲线" },
                    { v: "net", name: "上下行", text: "上传与下载速度" }, { v: "all", name: "综合监测", text: "负载、网速与磁盘" }]
            Rectangle {
                id: opt
                required property var modelData
                readonly property bool picked: sec.style === modelData.v
                Layout.fillWidth: true
                implicitHeight: 46
                radius: 10
                opacity: 0.45 // 常驻样式 暂未支持: the pick is kept but the bar does not read it
                color: picked ? Qt.rgba(96 / 255, 164 / 255, 1, 0.14) : SetPal.c("#1c1c1e", "#f4f6f9")
                border.width: picked ? 1 : 0
                border.color: SetPal.accent
                Column {
                    x: 12; anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    SetText { px: 13; text: opt.modelData.name }
                    SetText { px: 11; color: SetPal.rowDesc; text: opt.modelData.text }
                }
                Rectangle { // the preview capsule
                    anchors.right: parent.right; anchors.rightMargin: 64; anchors.verticalCenter: parent.verticalCenter
                    width: 146; height: 28; radius: 14; color: "#000000"
                    SetText { anchors.centerIn: parent; px: 10; color: "#b4b4b4"; text: ({ "free": "CPU  GPU  内存", "rings": "C —  G —  M —", "cores": "CPU ▮▮▮▮▮▮▮▮", "pulse": "CPU  ———", "net": "↑ —  ↓ —", "all": "C G M ↑↓ 读写" })[opt.modelData.v] }
                }

            }
        }
        SetHint { text: "常驻样式暂未支持：岛上固定显示 CPU 与内存占用率。" }
    }
    SetLabel { text: "展开页"; enabled: sec.on }
    SetCard {
        enabled: sec.on
        SetHint { text: "展开页选择暂未支持：展开后总是先显示总览。" }
        SetSegmented { enabled: false; itemWidth: 44; value: sec.s.val("performance.page", "overview"); options: [{ value: "overview", label: "总览" }, { value: "cpu", label: "CPU" }, { value: "gpu", label: "显卡" }, { value: "mem", label: "内存" }, { value: "disk", label: "磁盘" }, { value: "net", label: "网络" }]; onPicked: v => sec.s.put("performance.page", v) }
        SetHint { text: "展开时先显示的页面。总览里点卡片进入详情，标题旁的返回键回到总览；移开鼠标收起后再展开，仍停在刚才的页面，点常驻指标或切到其它页面后从这里开始。硬件未提供的读数显示为 —。" }
        SetHint { text: "程序排行和分区容量只在展开页打开时统计，收起后停止。" }
    }
}
