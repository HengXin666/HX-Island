// SettingsWeather: 天气: the city (searched on Open-Meteo's geocoding API, the pick stored as city + lat / lon), the
// opt-in IP location with what a proxy does to it, the unit and the idle pill. Without a city the island sends no
// weather request at all.
import QtQuick
import QtQuick.Layouts
import HxUi

Page {
    id: root
    required property QtObject controller
    title: "天气"
    subtitle: "预报来自 Open-Meteo, 只在岛展开时读, 至少隔 15 分钟"
    function v(path) { root.controller.revision; return root.controller.value(path) }
    readonly property string city: v("providers.weather.city") || ""
    readonly property bool hasCoords: typeof v("providers.weather.lat") === "number" && typeof v("providers.weather.lon") === "number"

    Card {
        title: "城市"
        SettingRow {
            iconName: "map-pin"
            title: root.city !== "" ? root.city : "未设置城市"
            text: root.city === "" ? (root.v("providers.weather.ip_locate") ? "按 IP 定位 (见下方)" : "没设城市时岛不读天气, 天气页提示来这里设置")
                  : root.hasCoords ? Number(root.v("providers.weather.lat")).toFixed(4) + ", " + Number(root.v("providers.weather.lon")).toFixed(4)
                  : "按名字查 Open-Meteo 地理编码"
            Button {
                visible: root.city !== "" || root.hasCoords
                text: "清除"
                size: "sm"
                kind: "ghost"
                onClicked: root.controller.clearCity()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.space2
            SearchField {
                id: query
                objectName: "citySearch"
                Layout.fillWidth: true
                placeholderText: "输入城市名搜索, 如 杭州 或 Hangzhou"
                onAccepted: root.controller.searchCity(text)
            }
            Button {
                text: "搜索"
                iconName: "search"
                kind: "primary"
                loading: root.controller.searching
                enabled: query.text.trim() !== "" && !root.controller.searching
                onClicked: root.controller.searchCity(query.text)
            }
        }
        Text {
            Layout.fillWidth: true
            visible: root.controller.searchError !== ""
            text: root.controller.searchError
            color: Theme.warning
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
        Column {
            objectName: "cityResults"
            Layout.fillWidth: true
            visible: root.controller.cityResults.length > 0
            Repeater {
                model: root.controller.cityResults
                Rectangle {
                    id: hit
                    required property var modelData
                    required property int index
                    width: parent.width
                    height: 40
                    radius: Theme.radiusMd
                    color: pick.containsMouse ? Theme.accent : "transparent"
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.space3
                        anchors.rightMargin: Theme.space3
                        spacing: Theme.space3
                        Icon { name: "map-pin"; size: 14; color: Theme.mutedForeground }
                        Text {
                            Layout.maximumWidth: parent.width * 0.4
                            text: hit.modelData.name
                            color: Theme.foreground
                            font.pixelSize: Theme.fontBody
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: hit.modelData.label
                            color: Theme.textFaint
                            font.pixelSize: Theme.fontSmall
                            elide: Text.ElideRight
                        }
                        Text {
                            text: Number(hit.modelData.lat).toFixed(2) + ", " + Number(hit.modelData.lon).toFixed(2)
                            color: Theme.textFaint
                            font.pixelSize: Theme.fontCaption
                            font.features: { "tnum": 1 }
                        }
                    }
                    MouseArea {
                        id: pick
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: { root.controller.pickCity(hit.index); query.clear(); root.controller.searchCity("") }
                    }
                }
            }
        }
    }
    Card {
        title: "定位"
        SettingRow {
            iconName: "globe"
            title: "没设城市时按 IP 定位"
            text: "默认关。开着代理或 TUN 时得到的是代理出口所在的城市, 而且每次都会向 ipwho.is 发一个定位请求; 设了城市时不用"
            SettingSwitch { objectName: "ipLocate"; controller: root.controller; path: "providers.weather.ip_locate" }
        }
    }
    Card {
        title: "显示"
        SettingRow {
            iconName: "thermometer"
            title: "温度单位"
            SegmentedControl {
                size: "sm"
                model: ["摄氏 °C", "华氏 °F"]
                currentIndex: root.v("providers.weather.units") === "fahrenheit" ? 1 : 0
                onActivated: i => root.controller.setValue("providers.weather.units", i === 1 ? "fahrenheit" : "celsius")
            }
        }
        SettingRow {
            divider: true
            iconName: "cloud-sun"
            title: "小黑丸显示天气"
            text: "时间旁显示天气图标和温度, 用缓存里的值, 不为它联网"
            SettingSwitch { controller: root.controller; path: "providers.weather.pill" }
        }
    }
}
