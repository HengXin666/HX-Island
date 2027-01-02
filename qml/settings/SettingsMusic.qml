// 音乐 › 氛围光: music.ambient.* read live by IslandSurface (ambientOn / Place / Style / Intensity / colors).
pragma ComponentBehavior: Bound
import QtQuick
import HxUi

Page {
    id: pg
    required property var s
    title: "音乐"
    readonly property bool lit: pg.s.val("music.ambient.enabled", true)
    readonly property string place: pg.s.val("music.ambient.placement", "island")
    SettingsGroup {
        title: "氛围光"
        SettingRow {
            title: "音乐氛围光"; text: "播放音乐时跟随节奏发光；暂停或停止时不采集音频"
            ToggleSwitch { checked: pg.lit; onToggled: pg.s.put("music.ambient.enabled", checked) }
        }
        SettingRow {
            visible: pg.lit
            title: "位置"
            SetChoice { model: ["岛周围", "屏幕四边", "屏幕底部"]; values: ["island", "edges", "bottom"]; value: pg.place; onPicked: v => pg.s.put("music.ambient.placement", v) }
        }
        SettingRow {
            visible: pg.lit
            title: "样式"; text: pg.s.val("music.ambient.style", "ring") === "glow" && pg.place !== "island" ? "三色光晕只在岛周围显示" : ""
            SetPicker {
                value: pg.s.val("music.ambient.style", "ring")
                options: [{ value: "ring", text: "圆环频谱" }, { value: "glow", text: "三色光晕" }, { value: "halo", text: "柔光呼吸" },
                          { value: "ripple", text: "节拍涟漪" }, { value: "bars", text: "频谱线" }, { value: "ribbon", text: "流光" },
                          { value: "sparkle", text: "星光粒子" }]
                onPicked: v => pg.s.put("music.ambient.style", v)
            }
        }
        SettingRow {
            visible: pg.lit
            title: "强度"
            Slider { implicitWidth: 220; from: 10; to: 100; stepSize: 5; showValue: true; suffix: "%"; value: Math.round(pg.s.val("music.ambient.intensity", 0.7) * 100); onMoved: pg.s.put("music.ambient.intensity", value / 100) }
        }
        SettingRow {
            visible: pg.lit
            title: "颜色"
            SetChoice { model: ["专辑封面", "主题色", "自定义"]; values: ["art", "accent", "custom"]; value: pg.s.val("music.ambient.color", "art"); onPicked: v => pg.s.put("music.ambient.color", v) }
        }
        SettingRow {
            visible: pg.lit && pg.s.val("music.ambient.color", "art") === "custom"
            title: "自定义颜色"
            Repeater {
                model: ["#8b6cff", "#ff5c8a", "#ff8a3d", "#ffd23d", "#3ddc84", "#3ad0ff", "#ffffff"]
                Rectangle {
                    id: sw
                    required property string modelData
                    readonly property bool chosen: pg.s.val("music.ambient.custom_color", "#8b6cff") === modelData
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
