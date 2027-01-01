pragma Singleton
import QtQuick

// 岛仔 (Renly1994/xiaotang-daozai, MIT) classic-dark (经典黑) frame tokens, copied literally.
QtObject {
    // geometry — daozai src/app.rs:28-74
    readonly property int kPW: 419          // daozai src/app.rs:29 展开面板宽
    readonly property int kPH: 140          // daozai src/app.rs:30 展开面板高 (min)
    readonly property int kBAR_W: 163       // daozai src/app.rs:57 收起药丸宽
    readonly property int kBAR_H: 30        // daozai src/app.rs:58 收起药丸高
    readonly property int kBAR_W_MIN: 44    // daozai src/app.rs:65 极简小条
    readonly property real kBAR_H_MIN: 4.5  // daozai src/app.rs:66
    readonly property real kFLARE: 17.6     // daozai src/app.rs:68 顶部外翻肩宽
    readonly property int kFLARE_H: 16      // daozai src/app.rs:69
    readonly property int kRAD: 33          // daozai src/app.rs:70 底部圆角
    readonly property real kRAD_COLLAPSED: 12.5 // daozai src/app.rs:4065 collapsed notch bottom radius
    readonly property int kBAR_MIN_W: 96    // daozai src/bar_layout.rs:168 resident row min width
    readonly property int kRESIDENT_GAP: 12 // daozai src/bar_layout.rs:190
    readonly property int kPILL_GAP: 6      // daozai src/app.rs:75
    readonly property int kLYRIC_BAR_W: 300 // daozai src/app.rs:60
    readonly property int kNAV_ARROW_X: 21  // daozai src/app.rs:31
    readonly property int kNAV_ARROW_HIT_RADIUS: 13 // daozai src/app.rs:32
    readonly property int kSTATUS_BODY_MARGIN: kNAV_ARROW_X + kNAV_ARROW_HIT_RADIUS + 4 // daozai src/app.rs:33
    readonly property int kPAGE_SHORTCUT_ROW_H: 24 // daozai src/app.rs:34
    readonly property int kPAGE_SLIDE: 32   // daozai src/app.rs:124
    readonly property int kPAGE_TURN_MS: 340 // daozai src/app.rs:125 PAGE_TURN_DURATION
    readonly property int kWEATHER_H: 232   // daozai src/app.rs:55
    readonly property int kCALENDAR_H: 216  // daozai src/app.rs:56
    readonly property int kPERF_PAGE_H: 360 // daozai src/performance_ui.rs:39
    // resident (常驻) slot widths — daozai src/bar_layout.rs:20 WIDTHS
    readonly property var kRESIDENT_WIDTHS: ({ clock: 44, battery: 20, quota: 27, weather: 38, music: 14, bell: 20, pet: 32 })
    // resident default order — daozai src/bar_layout.rs:22 DEFAULT_ORDER
    readonly property var kRESIDENT_ORDER: ["battery", "pet", "clock", "weather", "quota", "music", "focus", "performance", "bluetooth"]
    // pages — daozai src/app.rs:102, model.rs:575 (page_order / visible_pages defaults)
    readonly property var kPAGE_NAMES: ["音乐", "专注", "健康", "置物架", "待办", "邮箱", "AI 额度", "日程", "天气", "系统性能", "无线设备", "时光岛", "工作台"]
    readonly property var kPAGE_KEYS: ["music", "focus", "health", "shelf", "tasks", "mail", "quota", "calendar", "weather", "performance", "wireless", "time-island", "workbench"]
    readonly property var kPAGE_ORDER: [12, 0, 1, 2, 3, 4, 5, 6, 7, 8, 11, 9, 10]
    readonly property var kPAGE_VISIBLE: [true, true, true, true, true, true, true, true, true, false, true, true, false]
    // the resident bar's face: 岛仔 on Linux falls back to Noto Sans CJK SC for Latin and CJK alike (src/theme.rs:210-218;
    // Segoe UI / Selawik are Windows-only). Qt falls back to the default font where it is missing
    readonly property string kFONT: "Noto Sans CJK SC"
    // colors — daozai src/theme.rs:13-37
    readonly property color kBG: "#000000"
    readonly property color kRED: Qt.rgba(242/255, 48/255, 70/255, 1)
    readonly property color kBLUE: Qt.rgba(62/255, 172/255, 248/255, 1)
    readonly property color kLINK: Qt.rgba(10/255, 132/255, 255/255, 1)
    readonly property color kCYAN: Qt.rgba(102/255, 219/255, 255/255, 1)
    readonly property color kGREEN: Qt.rgba(48/255, 209/255, 88/255, 1)
    readonly property color kCHARGE: Qt.rgba(33/255, 235/255, 84/255, 1)
    readonly property color kGRAY: Qt.rgba(178/255, 178/255, 186/255, 1)
    readonly property color kDIM: Qt.rgba(142/255, 142/255, 153/255, 1)
    readonly property color kBTN: Qt.rgba(40/255, 40/255, 43/255, 1)
    readonly property color kBTN_HOVER: Qt.rgba(56/255, 56/255, 60/255, 1)
    readonly property color kCARD: Qt.rgba(22/255, 22/255, 24/255, 1)
    readonly property color kTRACK: Qt.rgba(36/255, 36/255, 39/255, 1)
    readonly property color kARROW_BG: Qt.rgba(48/255, 48/255, 51/255, 1)
    readonly property color kYELLOW: Qt.rgba(255/255, 196/255, 61/255, 1)
    readonly property color kORANGE: Qt.rgba(255/255, 138/255, 61/255, 1)
}
