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
        SetRow { title: "岛上歌词"; description: "播放时收起的岛显示当前句，其他常驻图标暂时隐藏；无同步歌词时显示封面和歌名"; checked: sec.s.val("music.island_lyrics", false); onToggled: v => sec.s.put("music.island_lyrics", v) }
        SetSeparator {}
        SetRow { title: "展开时显示歌词"; description: "在播放器右侧同步滚动"; checked: sec.s.val("music.expanded_lyrics", true); onToggled: v => sec.s.put("music.expanded_lyrics", v) }
        SetSeparator {}
        Item {
            Layout.fillWidth: true
            implicitHeight: 30
            SetText { anchors.verticalCenter: parent.verticalCenter; px: 12.5; text: "时间偏移" }
            SetStepper { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; from: -5; to: 5; step: 0.05; decimals: 2; suffix: " 秒"; value: sec.s.val("music.lyrics_offset", 0.35); onMoved: v => sec.s.put("music.lyrics_offset", v) }
        }
        SetHint { text: "歌词和歌声对不上时调整：正数提前，负数延后；默认提前 0.35 秒。" }
    }
    Item { implicitHeight: 3 }
    SetCard {
        enabled: sec.on
        SetRow { title: "浏览器媒体"; description: "在音乐页控制浏览器标为音乐的内容。只有标题时不查询歌词。"; checked: sec.s.val("music.browser_media", false); onToggled: v => sec.s.put("music.browser_media", v) }
    }
    SetLabel { text: "音乐应用快捷入口"; enabled: sec.on }
    SetCard {
        enabled: sec.on
        SetControlRow { title: "手动添加"; SetButton { text: "＋ 添加音乐应用" } }
        SetHint { text: "没有歌曲时，音乐页先显示自动识别的播放器，再按添加顺序显示下列应用。每页最多 8 款，点标题旁的箭头翻页。" }
        SetHint { text: "点击入口会打开播放器。是否自动播放由播放器设置决定。" }
    }
}
