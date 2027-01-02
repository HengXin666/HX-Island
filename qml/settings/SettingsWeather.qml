// 天气: the keys WeatherProvider reads (#152): the selected city (providers.weather.city + lat / lon), else the first
// of providers.weather.cities (this window's list, up to 5); any city: never located. No city: the desktop's location
// (xdg portal, never the IP) only while providers.weather.auto_locate is on, else no request at all. Every change is
// one write, and the provider is rebuilt live (ConfigWatcher → applyConfig). 添加城市 asks Open-Meteo's geocoding
// only when searched (SettingsController.searchCity) and makes the new city the one in use at once.
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import HxUi

Page {
    id: pg
    required property var s
    title: "天气"
    subtitle: "数据来自 Open-Meteo；离线时保留上次天气"
    readonly property bool autoLocate: pg.s.val("providers.weather.auto_locate", false)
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
    // the city in use: the selected one, else the first saved (what the provider reads)
    function inUse(c, i) { return pg.city === "" && pg.lat === null ? i === 0 : pg.same(c) }
    readonly property var now: { pg.s.controller.revision; return pg.s.controller.weatherNow ? pg.s.controller.weatherNow() : ({}) }
    readonly property bool hasData: !!pg.now && pg.now.temp !== undefined
    // opened from the island's 设置城市 / 去设置城市 (#171): with no city yet the cursor waits in 添加城市
    Component.onCompleted: if (pg.saved.length === 0) field.forceActiveFocus()
    function pick(c) {
        return { "providers.weather.city": c.name, "providers.weather.lat": c.lat === undefined ? null : c.lat,
                 "providers.weather.lon": c.lon === undefined ? null : c.lon, "providers.weather.auto_locate": false }
    }
    function useCity(c) { pg.s.putAll(pg.pick(c)) }
    function setAuto(on) {
        if (pg.saved.length > 0) return // a saved city always wins: never locate while one is there
        pg.s.putAll({ "providers.weather.auto_locate": on, "providers.weather.city": "", "providers.weather.lat": null, "providers.weather.lon": null })
    }
    function removeCity(c, i) {
        const list = pg.saved.filter(x => x !== c)
        let m = { "providers.weather.cities": list }
        if (pg.inUse(c, i))
            m = Object.assign(m, list.length > 0 ? pg.pick(list[0])
                                                 : { "providers.weather.city": "", "providers.weather.lat": null, "providers.weather.lon": null })
        pg.s.putAll(m)
    }
    function addResult(r) {
        const c = { name: r.name, label: r.label, lat: Math.round(r.lat * 10000) / 10000, lon: Math.round(r.lon * 10000) / 10000 }
        // the list and the new city as the one in use, in one write: the island switches to it at once
        pg.s.putAll(Object.assign({ "providers.weather.cities": pg.saved.concat([c]) }, pg.pick(c)))
        field.text = ""
    }
    SettingsGroup {
        title: "当前"
        SettingRow {
            title: pg.now && pg.now.temp !== undefined ? (pg.now.place || "当前位置") : "尚无天气数据"
            text: pg.now && pg.now.temp !== undefined
                  ? Math.round(pg.now.temp) + "° " + (pg.now.text || "") + " · 体感 " + Math.round(pg.now.feels) + "° · 湿度 " + pg.now.humidity + "%"
                  : (pg.saved.length === 0 && !pg.autoLocate ? "还没有城市：在下面「添加城市」输入城市名（不会按 IP 定位）"
                     : pg.saved.length > 0 ? "已选城市，还没取到天气：检查网络后稍候" : "在下面添加或选择城市")
        }
    }
    SettingsGroup {
        title: "位置"
        SettingRow {
            iconName: "map-pin"
            title: "自动定位"
            text: pg.saved.length > 0 ? "已添加城市：不会定位" : "用系统定位服务（不看 IP，不走代理）；取不到时请添加城市"
            enabled: pg.saved.length === 0
            opacity: enabled ? 1 : 0.5
            ToggleSwitch { checked: pg.autoLocate && pg.saved.length === 0; onToggled: pg.setAuto(checked) }
        }
        Repeater {
            model: pg.saved
            SettingRow {
                id: crow
                required property var modelData
                required property int index
                readonly property bool chosen: pg.inUse(modelData, index)
                title: modelData.name
                text: modelData.label || ""
                // #171: 使用中 only once the island has this city's weather; selected but nothing read yet says so
                Button { size: "sm"; kind: crow.chosen && pg.hasData ? "primary" : "secondary"
                         text: !crow.chosen ? "使用" : pg.hasData ? "使用中" : "已选 · 暂无数据"; enabled: !crow.chosen; onClicked: pg.useCity(crow.modelData) }
                IconButton { iconName: "trash"; size: Theme.controlHeightSm; tip: "移除"; onClicked: pg.removeCity(crow.modelData, crow.index) }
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
