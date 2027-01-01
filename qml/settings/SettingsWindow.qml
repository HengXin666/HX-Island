// SettingsWindow: HX-Island's settings, a normal window (not the island's layer surface) laid out 1:1 like 岛仔's
// 「岛仔设置」: 690×560, at least 600×450 (daozai src/extras.rs:3346). Opened by the island's gear (this page's section),
// the tray drawer's 设置…, a card's settings:<section> action or `hx-island --settings [section]`. Every control
// writes its key to config.json at once through SettingsController; the island watches the file and applies it live,
// so there is no 保存 button. 主题 (general.settings_theme) follows the system, or is 浅色 / 深色.
//   SettingsWindow { controller: SettingsController }   (made by src/ui/settings_window.cpp, one at a time)
import QtQuick
import QtQuick.Window

Window {
    id: win
    objectName: "settingsWindow"
    required property QtObject controller
    width: 690
    height: 560
    minimumWidth: 600
    minimumHeight: 450
    title: "HX-Island 设置"
    // an ordinary xdg toplevel (never the island's layer surface): it takes keyboard focus, so text-input reaches it
    flags: Qt.Window
    color: SetPal.content
    readonly property string theme: { win.controller.revision; return win.controller.value("general.settings_theme") || "system" }
    Binding {
        target: SetPal
        property: "dark"
        value: win.theme === "dark" || (win.theme !== "light" && Qt.styleHints.colorScheme !== Qt.ColorScheme.Light)
    }
    SetRoot {
        anchors.fill: parent
        controller: win.controller
        onOpenPage: key => { win.controller.openPage(key); win.close() }
    }
}
