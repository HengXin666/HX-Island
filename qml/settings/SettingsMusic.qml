// 音乐 › 氛围光: music.ambient.* read live by IslandSurface (ambientOn / Place / Style / Intensity / Sensitivity /
// colors). The preview at the top (AmbientPreview, HX-UI-Qt's demo track through HX-UI-Qt's analyzer) follows every
// control below as it changes.
pragma ComponentBehavior: Bound
import QtQuick
import HxUi

Page {
    id: pg
    required property var s
    title: "音乐"
    readonly property bool lit: pg.s.val("music.ambient.enabled", true)
    readonly property string place: { const p = pg.s.val("music.ambient.placement", "island"); return p === "bottom" ? "lower" : p }
    readonly property string style: pg.s.val("music.ambient.style", "hxring")
    readonly property real intensity: pg.s.val("music.ambient.intensity", 0.7)
    readonly property real sensitivity: pg.s.val("music.ambient.sensitivity", 1)
    readonly property string colorSource: pg.s.val("music.ambient.color", "art")
    readonly property string custom: pg.s.val("music.ambient.custom_color", "#8b6cff")
    // the preview has no album: 专辑封面 shows a sample cover's colours
    readonly property var previewColors: colorSource === "custom" ? [custom, custom, custom]
                                       : colorSource === "accent" ? [Theme.brand.toString(), Qt.lighter(Theme.brand, 1.3).toString(), Qt.darker(Theme.brand, 1.2).toString()]
                                       : ["#ff8a5c", "#8b6cff", "#3ad0ff"]
    SettingsGroup {
        title: "氛围光"
        SettingRow {
            title: "音乐氛围光"; text: "播放音乐时跟随节奏发光；暂停或停止时不采集音频"
            ToggleSwitch { checked: pg.lit; onToggled: pg.s.put("music.ambient.enabled", checked) }
        }
        SettingRow {
            visible: pg.lit
            title: "预览"; text: "随下面每一项实时变化（示例节奏，无声）"
            property string keywords: "氛围光 预览 preview"
            AmbientPreview {
                id: preview
                objectName: "ambientPreview"
                width: 300; height: 172
                placement: pg.place
                style: pg.style
                intensity: pg.intensity
                sensitivity: pg.sensitivity
                colors: pg.previewColors
                Accessible.role: Accessible.Animation
                Accessible.name: "氛围光预览"
            }
        }
        SettingRow {
            visible: pg.lit
            title: "位置"; text: pg.place === "island" ? "" : "屏幕上的光是单独的穿透层：不挡鼠标、不抢焦点；全屏窗口会盖住它。仅 Wayland。"
            SetChoice { model: ["岛周围", "屏幕边缘", "下半屏", "全屏"]; values: ["island", "edges", "lower", "full"]; value: pg.place; onPicked: v => pg.s.put("music.ambient.placement", v) }
        }
        SettingRow {
            visible: pg.lit
            title: "样式"; text: pg.style === "glow" && pg.place !== "island" ? "三色光晕只在岛周围显示"
                              : pg.style.indexOf("hx") === 0 && pg.place === "island" ? "岛周围空间小，HX-UI 样式沿岛的轮廓显示" : ""
            SetPicker {
                value: pg.style
                options: [{ value: "hxring", text: "圆环频谱 (HX-UI)" }, { value: "hxbars", text: "频谱柱 (HX-UI)" },
                          { value: "hxcenter", text: "中心频谱 (HX-UI)" }, { value: "hxmirror", text: "镜像频谱 (HX-UI)" },
                          { value: "hxbeat", text: "节拍光晕 (HX-UI)" }, { value: "hxwaves", text: "和声波 (HX-UI)" },
                          { value: "hxscope", text: "示波器 (HX-UI)" },
                          { value: "ring", text: "轮廓频谱" }, { value: "glow", text: "三色光晕" }, { value: "halo", text: "柔光呼吸" },
                          { value: "ripple", text: "节拍涟漪" }, { value: "bars", text: "频谱线" }, { value: "ribbon", text: "流光" },
                          { value: "sparkle", text: "星光粒子" }]
                onPicked: v => pg.s.put("music.ambient.style", v)
            }
        }
        SettingRow {
            visible: pg.lit
            title: "强度"; text: "大小与亮度，最高 200%"
            Slider { implicitWidth: 220; from: 10; to: 200; stepSize: 5; showValue: true; suffix: "%"; value: Math.round(pg.intensity * 100); onMoved: pg.s.put("music.ambient.intensity", value / 100) }
        }
        SettingRow {
            visible: pg.lit
            title: "灵敏度"; text: "安静的歌调高，吵的歌调低"
            Slider { implicitWidth: 220; from: 0.5; to: 2; stepSize: 0.1; decimals: 1; showValue: true; suffix: "×"; value: pg.sensitivity; onMoved: pg.s.put("music.ambient.sensitivity", Math.round(value * 10) / 10) }
        }
        SettingRow {
            visible: pg.lit
            title: "颜色"
            SetChoice { model: ["专辑封面", "主题色", "自定义"]; values: ["art", "accent", "custom"]; value: pg.colorSource; onPicked: v => pg.s.put("music.ambient.color", v) }
        }
        SettingRow {
            visible: pg.lit && pg.colorSource === "custom"
            title: "自定义颜色"
            Repeater {
                model: ["#8b6cff", "#ff5c8a", "#ff8a3d", "#ffd23d", "#3ddc84", "#3ad0ff", "#ffffff"]
                Rectangle {
                    id: sw
                    required property string modelData
                    readonly property bool chosen: pg.custom === modelData
                    width: 22; height: 22; radius: 11; color: modelData
                    border.width: chosen ? 2 : 1; border.color: chosen ? Theme.foreground : Theme.border
                    Accessible.role: Accessible.RadioButton; Accessible.name: modelData; Accessible.checked: chosen
                    TapHandler { onTapped: pg.s.put("music.ambient.custom_color", sw.modelData) }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
            }
        }
    }
}
