// 天气: where WeatherProvider looks (providers.weather.ip_locate, or city + lat / lon; rebuilt live) and the saved
// cities to switch between (providers.weather.cities, this window's list, up to 5). Nothing picked: no request at
// all (#70). 添加城市 asks Open-Meteo's geocoding only when searched (SettingsController.searchCity).
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import HxUi

Page {
    id: pg
    required property var s
    title: "天气"
    subtitle: "数据来自 Open-Meteo；离线时保留上次天气"
    readonly property bool ipLocate: pg.s.val("providers.weather.ip_locate", false)
    readonly property string city: pg.s.val("providers.weather.city", "")
    readonly property var lat: pg.s.val("providers.weather.lat", null)
    readonly property var lon: pg.s.val("providers.weather.lon", null)
    readonly property var saved: {
        const list = pg.s.val("providers.weather.cities", [])
        const out = Array.isArray(list) ? list.slice(0, 5) : []
        if (pg.city !== "" && !out.some(c => pg.same(c)))
            out.unshift({ name: pg.city, label: "", lat: pg.lat, lon: pg.lon })
        return out
    }
    function same(c) {
        if (pg.lat !== null && c.lat !== undefined && c.lat !== null)
            return Math.abs(c.lat - pg.lat) < 0.001 && Math.abs(c.lon - pg.lon) < 0.001
        return c.name === pg.city
    }
    readonly property var now: { pg.s.controller.revision; return pg.s.controller.weatherNow ? pg.s.controller.weatherNow() : ({}) }
    function useCity(c) {
        pg.s.putAll({ "providers.weather.city": c.name, "providers.weather.lat": c.lat === undefined ? null : c.lat,
                      "providers.weather.lon": c.lon === undefined ? null : c.lon, "providers.weather.ip_locate": false })
    }
    function useAuto() {
        pg.s.putAll({ "providers.weather.ip_locate": true, "providers.weather.city": "", "providers.weather.lat": null, "providers.weather.lon": null })
    }
    function removeCity(c) {
        const m = { "providers.weather.cities": pg.saved.filter(x => x !== c) }
        if (pg.same(c)) { m["providers.weather.city"] = ""; m["providers.weather.lat"] = null; m["providers.weather.lon"] = null }
        pg.s.putAll(m)
    }
    function addResult(r) {
        const c = { name: r.name, label: r.label, lat: Math.round(r.lat * 10000) / 10000, lon: Math.round(r.lon * 10000) / 10000 }
        pg.s.put("providers.weather.cities", pg.saved.concat([c]))
        pg.useCity(c)
        field.text = ""
    }
    SettingsGroup {
        title: "当前"
        SettingRow {
            title: pg.now && pg.now.temp !== undefined ? (pg.now.place || "当前位置") : "尚无天气数据"
            text: pg.now && pg.now.temp !== undefined
                  ? Math.round(pg.now.temp) + "° " + (pg.now.text || "") + " · 体感 " + Math.round(pg.now.feels) + "° · 湿度 " + pg.now.humidity + "%"
                  : "在下面选择自动定位或一个城市"
        }
    }
    SettingsGroup {
        title: "位置"
        SettingRow {
            iconName: "map-pin"
            title: "自动定位"; text: "按网络出口识别所在城市；使用代理时可能是代理所在地"
            ToggleSwitch { checked: pg.ipLocate && pg.city === ""; onToggled: checked ? pg.useAuto() : pg.s.put("providers.weather.ip_locate", false) }
        }
        Repeater {
            model: pg.saved
            SettingRow {
                id: crow
                required property var modelData
                readonly property bool chosen: !pg.ipLocate && pg.city !== "" && pg.same(modelData)
                title: modelData.name
                text: modelData.label || ""
                Button { size: "sm"; kind: crow.chosen ? "primary" : "secondary"; text: crow.chosen ? "使用中" : "使用"; enabled: !crow.chosen; onClicked: pg.useCity(crow.modelData) }
                IconButton { iconName: "trash"; size: Theme.controlHeightSm; tip: "移除"; onClicked: pg.removeCity(crow.modelData) }
            }
        }
        SettingRow {
            visible: pg.saved.length < 5
            title: "添加城市"
            TextField {
                id: field
                implicitWidth: 220; size: "sm"; iconName: "search"; placeholderText: "城市名，回车搜索"
                onAccepted: if (text.trim() !== "") pg.s.controller.searchCity(text.trim())
            }
        }
        Repeater {
            model: field.text.trim() !== "" ? pg.s.controller.cityResults : []
            SettingRow {
                id: rrow
                required property var modelData
                title: modelData.name
                text: modelData.label || ""
                Button { size: "sm"; text: "添加"; onClicked: pg.addResult(rrow.modelData) }
            }
        }
        SettingRow {
            visible: field.text.trim() !== "" && (pg.s.controller.searching || pg.s.controller.searchError !== "")
            title: pg.s.controller.searching ? "搜索中…" : pg.s.controller.searchError
        }
    }
}
