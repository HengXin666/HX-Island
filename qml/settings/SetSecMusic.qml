// 音乐 (daozai src/extras.rs tab 1). Kept in music.* (lyrics switches, offset, browser media).
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    readonly property bool on: sec.s.moduleOn("music")
    SetFeatureHeader { icon: "music"; name: "音乐"; description: "播放控制与同步歌词"; on: sec.on; onOpen: sec.s.openPage("music"); onEnable: sec.s.setModule("music", true) }
    SetLabel { text: "歌词"; enabled: sec.on }
    SetCard {
        enabled: sec.on
        SetRow { enabled: false; title: "岛上歌词"; description: "暂未支持。播放时收起的岛显示当前句，其他常驻图标暂时隐藏；无同步歌词时显示封面和歌名"; checked: sec.s.val("music.island_lyrics", false); onToggled: v => sec.s.put("music.island_lyrics", v) }
        SetSeparator {}
        SetRow { enabled: false; title: "展开时显示歌词"; description: "暂未支持。在播放器右侧同步滚动"; checked: sec.s.val("music.expanded_lyrics", true); onToggled: v => sec.s.put("music.expanded_lyrics", v) }
        SetSeparator {}
        Item {
            Layout.fillWidth: true
            implicitHeight: 30
            SetText { anchors.verticalCenter: parent.verticalCenter; px: 12.5; text: "时间偏移" }
            SetStepper { enabled: false; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; from: -5; to: 5; step: 0.05; decimals: 2; suffix: " 秒"; value: sec.s.val("music.lyrics_offset", 0.35); onMoved: v => sec.s.put("music.lyrics_offset", v) }
        }
        SetHint { text: "歌词选项暂未支持：岛上还没有同步歌词数据。" }
    }
    Item { implicitHeight: 3 }
    SetCard {
        enabled: sec.on
        SetRow { enabled: false; title: "浏览器媒体"; description: "暂未支持。在音乐页控制浏览器标为音乐的内容。只有标题时不查询歌词。"; checked: sec.s.val("music.browser_media", false); onToggled: v => sec.s.put("music.browser_media", v) }
    }
    SetLabel { text: "氛围光"; enabled: sec.on }
    // 音乐氛围光 (#v1): the playing song's light around the island, on the screen's four edges, or along its bottom.
    // Every choice is a live preview driven by a made-up song (DemoAudio) while this page is on screen.
    SetCard {
        id: amb
        enabled: sec.on
        readonly property bool lit: sec.s.val("music.ambient.enabled", true)
        readonly property string place: sec.s.val("music.ambient.placement", "island")
        readonly property string style: sec.s.val("music.ambient.style", "ring")
        readonly property real strength: sec.s.val("music.ambient.intensity", 0.7)
        readonly property string colorSource: sec.s.val("music.ambient.color", "art")
        readonly property string custom: sec.s.val("music.ambient.custom_color", "#8b6cff")
        readonly property var demoColors: colorSource === "custom" ? [custom, custom, custom]
                                          : colorSource === "accent" ? ["#0a84ff", "#5ac8fa", "#0060df"]
                                          : ["#ff8a5c", "#8b6cff", "#3ad0ff"] // an album cover's three colours
        readonly property bool previewing: sec.on && lit && sec.visible && (!Window.window || Window.window.visible)
        DemoAudio { id: demo; running: amb.previewing }
        SetRow { title: "音乐氛围光"; description: "播放音乐时跟随节奏发光；暂停或停止时不采集音频"; checked: amb.lit; onToggled: v => sec.s.put("music.ambient.enabled", v) }
        SetSeparator {}
        AmbientPreview {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.round(width * 0.5)
            enabled: amb.lit
            opacity: amb.lit ? 1 : 0.45
            audio: demo; card: amb.previewing ? demo.card : null
            placement: amb.place
            style: amb.style === "glow" ? "halo" : amb.style
            intensity: amb.strength
            colors: amb.demoColors
        }
        SetHint { text: "预览使用示例节奏；实际效果跟随正在播放的音乐和专辑封面颜色。" }
        SetLabel { text: "位置"; enabled: amb.lit }
        Grid {
            Layout.fillWidth: true
            enabled: amb.lit
            columns: 3
            spacing: 8
            readonly property real tileW: (width - 16) / 3
            Repeater {
                model: [{ v: "island", name: "灵动岛周围" }, { v: "edges", name: "屏幕四边" }, { v: "bottom", name: "屏幕底部" }]
                AmbientTile {
                    required property var modelData
                    width: parent.tileW
                    name: modelData.name
                    selected: amb.place === modelData.v
                    audio: demo; card: amb.previewing ? demo.card : null
                    placement: modelData.v
                    style: amb.style === "glow" ? "halo" : amb.style
                    intensity: amb.strength; colors: amb.demoColors
                    onPicked: sec.s.put("music.ambient.placement", modelData.v)
                }
            }
        }
        SetLabel { text: "样式"; enabled: amb.lit }
        Grid {
            Layout.fillWidth: true
            enabled: amb.lit
            columns: 3
            spacing: 8
            readonly property real tileW: (width - 16) / 3
            Repeater {
                model: [{ v: "ring", name: "圆环频谱" }, { v: "glow", name: "三色光晕" }, { v: "halo", name: "柔光呼吸" }, { v: "ripple", name: "节拍涟漪" },
                        { v: "bars", name: "频谱线" }, { v: "ribbon", name: "流光" }, { v: "sparkle", name: "星光粒子" }]
                AmbientTile {
                    required property var modelData
                    width: parent.tileW
                    name: modelData.name + (modelData.v === "glow" && amb.place !== "island" ? "（仅岛周围）" : "")
                    selected: amb.style === modelData.v
                    audio: demo; card: amb.previewing ? demo.card : null
                    placement: amb.place
                    style: modelData.v === "glow" ? "halo" : modelData.v
                    intensity: amb.strength; colors: amb.demoColors
                    onPicked: sec.s.put("music.ambient.style", modelData.v)
                }
            }
        }
        SetControlRow {
            title: "强度"
            enabled: amb.lit
            SetSlider { from: 10; to: 100; step: 5; value: Math.round(amb.strength * 100); suffix: "%"; onMoved: v => sec.s.put("music.ambient.intensity", v / 100) }
        }
        SetControlRow {
            title: "颜色"
            enabled: amb.lit
            SetSegmented {
                options: [{ value: "art", label: "专辑封面" }, { value: "accent", label: "主题色" }, { value: "custom", label: "自定义" }]
                value: amb.colorSource
                itemWidth: 70
                onPicked: v => sec.s.put("music.ambient.color", v)
            }
        }
        SetControlRow {
            title: "自定义颜色"
            visible: amb.colorSource === "custom"
            enabled: amb.lit
            Repeater {
                model: ["#8b6cff", "#ff5c8a", "#ff8a3d", "#ffd23d", "#3ddc84", "#3ad0ff", "#ffffff"]
                Rectangle {
                    required property string modelData
                    width: 22; height: 22; radius: 11
                    color: modelData
                    border.width: amb.custom === modelData ? 2 : 0
                    border.color: SetPal.text
                    TapHandler { onTapped: sec.s.put("music.ambient.custom_color", parent.modelData) }
                }
            }
        }
        SetHint { text: "屏幕四边和底部的光是单独的穿透层，不挡鼠标、不抢焦点；全屏窗口会盖住它。仅 Wayland。" }
    }
    SetLabel { text: "音乐应用快捷入口"; enabled: sec.on }
    SetCard {
        enabled: sec.on
        SetControlRow { title: "手动添加"; SetButton { text: "＋ 添加音乐应用" } }
        SetHint { text: "没有歌曲时，音乐页先显示自动识别的播放器，再按添加顺序显示下列应用。每页最多 8 款，点标题旁的箭头翻页。" }
        SetHint { text: "点击入口会打开播放器。是否自动播放由播放器设置决定。" }
    }
}
