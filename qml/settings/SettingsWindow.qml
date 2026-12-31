// SettingsWindow: HX-Island's settings, a normal window (not the island's layer surface) opened from the tray
// drawer's 设置…, the weather card's 去设置 or `hx-island --settings [section]`. Sections after 岛仔's settings:
// 通用, 页面管理, 天气, AI 额度, 提供者, 关于. Every control writes its key to config.json at once through the
// controller (SettingsController); the island watches the file and applies it live, so there is no 保存 button.
//   SettingsWindow { controller: SettingsController }   (made by src/ui/settings_window.cpp, one at a time)
import QtQuick
import QtQuick.Layouts
import HxUi

AppWindow {
    id: win
    objectName: "settingsWindow"
    required property QtObject controller
    readonly property var sections: [
        { id: "general", title: "通用", icon: "settings" },
        { id: "pages", title: "页面管理", icon: "layout-grid" },
        { id: "weather", title: "天气", icon: "cloud-sun" },
        { id: "aiquota", title: "AI 额度", icon: "gauge" },
        { id: "providers", title: "提供者", icon: "plug" },
        { id: "about", title: "关于", icon: "info" }
    ]
    readonly property var current: (controller && sections.find(s => s.id === controller.section)) || sections[0]

    width: 880
    height: 620
    title: "HX-Island 设置"
    titleText: current.title
    shadow: true

    sidebar: Sidebar {
        appName: "HX-Island"
        appVersion: win.controller.version ? "v" + win.controller.version : ""
        appIcon: "qrc:/qt/qml/IslandUi/assets/hx-island.png"
        expandedWidth: 200
        SidebarSection { text: "设置" }
        Repeater {
            model: win.sections
            SidebarItem {
                required property var modelData
                objectName: "settingsNav-" + modelData.id
                text: modelData.title
                iconName: modelData.icon
                selected: !!win.controller && win.controller.section === modelData.id
                onClicked: win.controller.section = modelData.id
            }
        }
    }

    Loader {
        anchors.fill: parent
        sourceComponent: win.current.id === "pages" ? pagesPage : win.current.id === "weather" ? weatherPage
                       : win.current.id === "aiquota" ? quotaPage : win.current.id === "providers" ? providersPage
                       : win.current.id === "about" ? aboutPage : generalPage
    }

    Component { id: generalPage; SettingsGeneral { controller: win.controller } }
    Component { id: pagesPage; SettingsPages { controller: win.controller } }
    Component { id: weatherPage; SettingsWeather { controller: win.controller } }
    Component { id: quotaPage; SettingsQuota { controller: win.controller } }
    Component { id: providersPage; SettingsProviders { controller: win.controller } }
    Component { id: aboutPage; SettingsAbout { controller: win.controller } }
}
