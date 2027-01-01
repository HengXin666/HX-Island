// SetPal: the settings window's colours, copied from 岛仔's settings (daozai src/extras.rs settings_* helpers,
// settings_color(ctx, dark, light)). `dark` follows 设置页外观 → 主题 (general.settings_theme: system | light | dark).
//   SetPal.dark = true;  color: SetPal.card
pragma Singleton
import QtQuick

QtObject {
    property bool dark: true
    function c(d, l) { return dark ? d : l }
    // window (extras.rs:3405, 3456)
    readonly property color sidebar: c("#1d1d20", "#edeff3")           // rgb(29,29,32)
    readonly property color content: c("#19191b", "#f6f7f9")           // rgb(25,25,27)
    readonly property color sideLine: c("#2e2e33", "#dadee5")          // rgb(46,46,51)
    readonly property color sideSelected: c("#2b2b2e", "#d6dde8")      // rgb(43,43,46) settings_sidebar_selected_color
    readonly property color sideHover: c("#1e1e21", "#e1e6ee")         // rgb(30,30,33)
    readonly property color sideText: c("#e1e1e1", "#373737")          // gray 225 / 55
    readonly property color sideHeading: c("#969696", "#696969")       // gray 150 / 105
    // search box (extras.rs:2565)
    readonly property color searchFill: c("#28282d", "#f8f9fc")
    readonly property color searchHover: c("#2e2e34", "#fcfdff")
    readonly property color searchFocus: c("#34343a", "#ffffff")
    readonly property color searchHint: c("#929292", "#7a7a7a")        // gray 146 / 122
    readonly property color searchText: c("#dadada", "#3c3c3c")        // gray 218 / 60
    // text
    readonly property color text: c("#ffffff", "#1e2229")              // override_text_color
    readonly property color rowDesc: c("#b9b9b9", "#525252")           // gray 185 / 82 (setting_row_text)
    readonly property color hint: c("#aaaaaa", "#5c5c5c")              // gray 170 / 92 (settings_hint)
    readonly property color label: c("#b9b9b9", "#464646")             // gray 185 / 70 (settings_label)
    readonly property color intro: c("#b4b4b4", "#4b4b4b")             // gray 180 / 75
    readonly property color featureDesc: c("#afafaf", "#5a5a5a")       // gray 175 / 90
    readonly property color weak: c("#8c8c8c", "#808080")              // egui weak_text_color
    readonly property color warn: c("#eeb55b", "#8b580c")              // rgb(238,181,91)
    readonly property color accent: c("#60a4ff", "#226cdc")            // rgb(96,164,255) weather accent
    // controls
    readonly property color card: c("#232326", "#ffffff")              // rgb(35,35,38) settings_card
    readonly property color separator: c("#343439", "#e9ebf0")         // rgb(52,52,57)
    readonly property color switchOn: "#30b85c"                        // rgb(48,184,92)
    readonly property color switchOff: c("#525257", "#cbcfd6")         // rgb(82,82,87)
    readonly property color segBg: c("#1c1c1e", "#e6e9ee")             // rgb(28,28,30)
    readonly property color segSelected: c("#48484c", "#ffffff")       // rgb(72,72,76)
    readonly property color segText: c("#c8c8c8", "#464646")           // gray 200 / 70
    readonly property color button: c("#323236", "#e4e7ec")            // rgb(50,50,54)
    readonly property color buttonHover: c("#414147", "#d8dee7")       // rgb(65,65,71)
    readonly property color stepper: c("#303033", "#e5e8ee")           // rgb(48,48,51)
    readonly property color field: c("#19191c", "#f4f6f9")             // extreme_bg_color rgb(25,25,28)
    readonly property color chipOnText: c("#7fd69b", "#1d7a3c")
    readonly property color chipOnFill: c("#1c3324", "#e3f4e8")
    readonly property color chipOffText: c("#a0a0a0", "#696969")
    readonly property color chipOffFill: c("#2c2c30", "#e8ebf0")
    readonly property color advancedHover: c("#2c2c30", "#f2f4f7")
    readonly property color advancedText: c("#cdcdcd", "#3c3c3c")
    readonly property color handleDot: c("#9b9b9b", "#646464")         // gray 155 / 100 (page drag handle)
    readonly property color selection: c("#2d69a5", "#d1e2f8")         // rgb(45,105,165)
}
