// 天气 (daozai src/weather_ui.rs:1093-1300 weather_settings, with the 天气来源 cards of weather_source_ui.rs), folded with
// #152: one set of keys with the weather provider. 城市 lists 自动定位 (providers.weather.auto_locate: the desktop's
// location through the xdg portal, never the IP; only while no city is saved) and the saved cities
// (providers.weather.cities, up to 5); adding or picking a city writes city + lat / lon (the one in use) and the
// provider is rebuilt live. No city selected: the first saved one is used. 添加城市 searches Open-Meteo geocoding.
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic as C

SetSection {
    id: sec
    readonly property bool on: sec.s.moduleOn("weather")
    readonly property bool autoLocate: sec.s.val("providers.weather.auto_locate", false)
    readonly property string city: sec.s.val("providers.weather.city", "")
    readonly property var lat: sec.s.val("providers.weather.lat", null)
    readonly property var lon: sec.s.val("providers.weather.lon", null)
    readonly property var saved: {
        const list = sec.s.val("providers.weather.cities", [])
        const out = Array.isArray(list) ? list.slice(0, 5) : []
        // a city set by hand (or by the old settings window) is in the list too
        if (sec.city !== "" && !out.some(c => sec.same(c)))
            out.unshift({ name: sec.city, label: "", lat: sec.lat, lon: sec.lon })
        return out
    }
    // the city in use: the selected one, else the first saved (what the provider reads)
    function inUse(c, i) { return sec.city === "" && sec.lat === null ? i === 0 : sec.same(c) }
    function same(c) {
        if (sec.lat !== null && c.lat !== undefined && c.lat !== null)
            return Math.abs(c.lat - sec.lat) < 0.001 && Math.abs(c.lon - sec.lon) < 0.001
        return c.name === sec.city
    }
    readonly property var now: { sec.s.controller.revision; return sec.s.controller.weatherNow ? sec.s.controller.weatherNow() : ({}) }
    readonly property bool hasNow: now && now.temp !== undefined
    property int pickedResult: -1
    function pick(c) {
        return { "providers.weather.city": c.name, "providers.weather.lat": c.lat === undefined ? null : c.lat,
                 "providers.weather.lon": c.lon === undefined ? null : c.lon, "providers.weather.auto_locate": false }
    }
    function useCity(c) { sec.s.putAll(sec.pick(c)) }
    function useAuto() {
        if (sec.saved.length > 0) return // a saved city always wins: never locate while one is there
        sec.s.putAll({ "providers.weather.auto_locate": !sec.autoLocate, "providers.weather.city": "", "providers.weather.lat": null, "providers.weather.lon": null })
    }
    function removeCity(c, i) {
        const list = sec.saved.filter(x => x !== c)
        let m = { "providers.weather.cities": list }
        if (sec.inUse(c, i))
            m = Object.assign(m, list.length > 0 ? sec.pick(list[0])
                                                 : { "providers.weather.city": "", "providers.weather.lat": null, "providers.weather.lon": null })
        sec.s.putAll(m)
    }
    function addPicked() {
        const r = sec.s.controller.cityResults[sec.pickedResult]
        if (!r) return
        const c = { name: r.name, label: r.label, lat: Math.round(r.lat * 10000) / 10000, lon: Math.round(r.lon * 10000) / 10000 }
        // the list and the new city as the one in use, in one write: the island switches to it at once
        sec.s.putAll(Object.assign({ "providers.weather.cities": sec.saved.concat([c]) }, sec.pick(c)))
        sec.pickedResult = -1
        field.text = ""
    }
    function deg(v) { return Math.round(v) + "°" }

    SetFeatureHeader { icon: "weather"; name: "天气"; description: "当地天气与七日预报"; on: sec.on; onOpen: sec.s.openPage("weather"); onEnable: sec.s.setModule("weather", true) }
    Item { implicitHeight: 4 - 5 + 5 }
    ColumnLayout {
        enabled: sec.on
        Layout.fillWidth: true
        spacing: 5
        opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
        // ---- hero: rgb(86,94,112) → rgb(52,58,72), 150 tall, radius 14, a soft glow right (weather_settings_hero) ----
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 150
            radius: 14
            gradient: Gradient {
                GradientStop { position: 0; color: "#565e70" }
                GradientStop { position: 1; color: "#343a48" }
            }
            Canvas { // c.glow(w-80, 64, 62, white α30): a soft radial light, clipped by nothing (it stays inside the card)
                x: parent.width - 80 - 62; y: 64 - 62; width: 124; height: 124
                onPaint: {
                    const g = getContext("2d"); g.reset()
                    const r = g.createRadialGradient(62, 62, 0, 62, 62, 62)
                    r.addColorStop(0, "rgba(255,255,255,0.22)"); r.addColorStop(0.55, "rgba(255,255,255,0.10)"); r.addColorStop(1, "rgba(255,255,255,0)")
                    g.fillStyle = r; g.fillRect(0, 0, 124, 124)
                }
            }
            Canvas { // the cloud (Kind::Cloud) at (w-74, 68), 70 wide
                x: parent.width - 74 - 35; y: 68 - 24; width: 70; height: 48
                onPaint: {
                    const g = getContext("2d"); g.reset()
                    g.fillStyle = "rgba(200,206,220,0.9)"
                    g.beginPath(); g.arc(48, 16, 10, 0, Math.PI * 2); g.fill()
                    g.fillStyle = "#ffffff"
                    g.beginPath(); g.arc(22, 30, 13, 0, Math.PI * 2); g.arc(38, 22, 16, 0, Math.PI * 2); g.arc(52, 32, 11, 0, Math.PI * 2); g.fill()
                    g.fillRect(14, 30, 42, 13)
                    g.beginPath(); g.arc(14, 36, 7, 0, Math.PI * 2); g.arc(56, 37, 6, 0, Math.PI * 2); g.fill()
                }
            }
            SetText { visible: !sec.hasNow; x: 22; y: 34 - height / 2; px: 15; font.weight: Font.DemiBold; text: "天气" }
            SetText { visible: !sec.hasNow; x: 22; y: 77 - height / 2; px: 22; font.weight: Font.Bold; text: "尚无天气数据" }
            SetText { visible: !sec.hasNow; x: 22; y: 103 - height / 2; width: parent.width - 150; px: 11.5; color: Qt.rgba(1, 1, 1, 205 / 255); text: "选择定位方式并应用位置后，这里会显示当前天气。" }
            SetText { visible: sec.hasNow; x: 35; y: 30 - height / 2; width: parent.width - 200; px: 15; font.weight: Font.DemiBold; text: sec.now.place || "" }
            SetText { id: bigTemp; visible: sec.hasNow; x: 22; y: 74 - height / 2; px: 46; font.weight: Font.Bold; text: sec.hasNow ? sec.deg(sec.now.temp) : "" }
            SetText { visible: sec.hasNow; x: 28 + bigTemp.width; y: 64 - height / 2; px: 14; font.weight: Font.DemiBold; text: sec.now.text || "" }
            SetText { visible: sec.hasNow && sec.now.high !== undefined; x: 28 + bigTemp.width; y: 84 - height / 2; px: 11.5; color: Qt.rgba(1, 1, 1, 205 / 255)
                      text: sec.hasNow && sec.now.high !== undefined ? "最高 " + sec.deg(sec.now.high) + "  最低 " + sec.deg(sec.now.low) : "" }
            Rectangle {
                visible: sec.hasNow
                x: 12; y: 108; width: parent.width - 24; height: 32; radius: 10; color: Qt.rgba(0, 0, 0, 46 / 255)
                SetText { x: 12; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 150; px: 11.5; color: Qt.rgba(1, 1, 1, 205 / 255)
                          text: sec.hasNow ? "体感 " + sec.deg(sec.now.feels) + "   湿度 " + sec.now.humidity + "%   风速 " + Math.round(sec.now.wind) + " km/h" : "" }
                SetText { anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter; px: 11; color: Qt.rgba(1, 1, 1, 160 / 255)
                          text: sec.hasNow ? "更新于 " + Qt.formatTime(new Date(sec.now.at), "hh:mm") : "" }
            }
        }
        Item { implicitHeight: 0 }
        Row {
            spacing: 6
            SetText { anchors.verticalCenter: parent.verticalCenter; px: 11.5; color: SetPal.weak; text: "天气数据来自" }
            SetText { anchors.verticalCenter: parent.verticalCenter; px: 12.5; text: "Open-Meteo"
                      HoverHandler { cursorShape: Qt.PointingHandCursor }
                      TapHandler { onTapped: Qt.openUrlExternally("https://open-meteo.com/") } }
            SetText { anchors.verticalCenter: parent.verticalCenter; px: 11.5; color: SetPal.weak; text: "· 离线时保留上次天气，温度转灰提示" }
        }
        Item { implicitHeight: 8 - 5 }
        SetLabel { text: "天气来源" }
        SetCard {
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                component Source: Rectangle {
                    id: src
                    property string name
                    property string tag
                    property var chips: []
                    property bool picked: false
                    property string glyph
                    property color iconFill
                    Layout.fillWidth: true
                    implicitHeight: 66
                    radius: 8
                    color: picked ? "#2c3544" : SetPal.card
                    border.width: 1
                    border.color: picked ? "#5893e2" : SetPal.c("#3c3c42", "#d6dae1")
                    Rectangle {
                        x: 10; y: 11; width: 24; height: 24; radius: 6; color: src.iconFill
                        SetText { anchors.centerIn: parent; px: 14; text: src.glyph; color: src.picked ? "#60a4ff" : "#7fd69b" }
                    }
                    SetText { x: 42; y: 23 - height / 2; width: parent.width - 100; px: 13.5; text: src.name }
                    Rectangle {
                        anchors.right: parent.right; anchors.rightMargin: 10; y: 13; height: 20; width: tg.implicitWidth + 12; radius: 5
                        color: src.tag === "Key" ? "#3e3424" : "#2b2b2f"
                        SetText { id: tg; anchors.centerIn: parent; px: 11; text: src.tag; color: src.tag === "Key" ? "#e6b455" : SetPal.weak }
                    }
                    Row {
                        x: 42; y: 50 - 10
                        spacing: 6
                        Repeater {
                            model: src.chips
                            Rectangle {
                                required property var modelData
                                height: 20; width: ct.implicitWidth + 12; radius: 5
                                color: modelData.green ? "#243c2c" : "#2b2b2f"
                                SetText { id: ct; anchors.centerIn: parent; px: 11; text: parent.modelData.t; color: parent.modelData.green ? "#7fd69b" : SetPal.weak }
                            }
                        }
                    }
                }
                Source { picked: true; name: "Open-Meteo"; tag: "默认"; glyph: "◎"; iconFill: "#36455b"; chips: [{ t: "海外" }, { t: "免费", green: true }] }
                Source { enabled: false; opacity: 0.45; name: "和风天气"; tag: "Key"; glyph: "⌖"; iconFill: "#2b3b34"; chips: [{ t: "国内" }, { t: "免费额度", green: true }] }
            }
            SetText { Layout.fillWidth: true; px: 12; color: SetPal.rowDesc; text: "当前生效：Open-Meteo" }
            SetHint { text: "无需 Key。点击应用后使用 Open-Meteo 自己的城市与定位设置。" }
        }
        Item { implicitHeight: 12 - 5 }
        SetLabel { text: "城市" }
        SetCard {
            spacing: 4
            component CityRow: Rectangle { // city_row (weather_ui.rs): 48 tall, radio, glyph, name 13.5 + detail 11
                id: cr
                property bool selected: false
                property bool removable: false
                property string title
                property string detail
                signal picked()
                signal removed()
                Layout.fillWidth: true
                implicitHeight: 48
                radius: 10
                color: selected ? "#2c3544" : crh.hovered ? SetPal.c("#2e2e34", "#f2f4f8") : SetPal.card
                border.width: selected ? 1 : 0
                border.color: SetPal.accent
                Rectangle { x: 18 - 7; y: 24 - 7; width: 14; height: 14; radius: 7; color: "transparent"; border.width: 1.4; border.color: cr.selected ? SetPal.accent : SetPal.weak }
                Rectangle { visible: cr.selected; x: 18 - 3.8; y: 24 - 3.8; width: 7.6; height: 7.6; radius: 3.8; color: SetPal.accent }
                Canvas { // the location glyph (auto) or a dot (a saved city without cached weather)
                    x: 48 - 6; y: 25 - 7; width: 12; height: 14
                    property bool pin: !cr.removable
                    property color ink: SetPal.weak
                    onPaint: {
                        const g = getContext("2d"); g.reset(); g.fillStyle = ink
                        if (pin) { g.beginPath(); g.arc(6, 5, 3.2, Math.PI, 0); g.lineTo(6, 11); g.closePath(); g.fill() }
                        else { g.beginPath(); g.arc(6, 6, 2.5, 0, Math.PI * 2); g.fill() }
                    }
                }
                SetText { x: 68; y: 17 - height / 2; width: cr.width - 68 - (cr.removable ? 40 : 16); px: 13.5; text: cr.title; color: cr.selected ? SetPal.accent : SetPal.text }
                SetText { x: 68; y: 34 - height / 2; width: cr.width - 68 - (cr.removable ? 40 : 16); px: 11; text: cr.detail; color: SetPal.weak }
                HoverHandler { id: crh; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: cr.picked() }
                Item {
                    visible: cr.removable
                    x: cr.width - 18 - 13; y: 24 - 13; width: 26; height: 26
                    Rectangle { anchors.centerIn: parent; width: 24; height: 24; radius: 12; color: Qt.rgba(1, 110 / 255, 110 / 255, 0.18); visible: xh.hovered }
                    SetText { anchors.centerIn: parent; px: 14; text: "×"; color: xh.hovered ? "#ff6e6e" : SetPal.weak }
                    HoverHandler { id: xh; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: cr.removed() }
                }
            }
            CityRow {
                enabled: sec.saved.length === 0
                opacity: enabled ? 1 : 0.5
                selected: sec.autoLocate && sec.saved.length === 0
                title: "自动定位"
                detail: sec.saved.length > 0 ? "已添加城市：不会定位" : "用系统定位服务（不看 IP，不走代理）；取不到时请添加城市"
                onPicked: sec.useAuto()
            }
            Repeater {
                model: sec.saved
                CityRow {
                    required property var modelData
                    required property int index
                    removable: true
                    selected: sec.inUse(modelData, index)
                    title: modelData.name
                    detail: modelData.label || ""
                    onPicked: sec.useCity(modelData)
                    onRemoved: sec.removeCity(modelData, index)
                }
            }
            Item { implicitHeight: 4 - 4 }
            SetHint {
                text: (sec.saved.length === 0 && !sec.autoLocate ? "还没有城市：岛上不会发出任何天气请求。" : "")
                    + "最多保存 5 个城市。点上方列表或岛上天气页的地点就能切换；只有当前城市会在后台定时更新。"
            }
        }
        SetLabel { text: "添加城市" }
        SetCard {
            SetHint { visible: sec.saved.length >= 5; text: "已保存 5 个城市，删除一个后再添加。" }
            SetControlRow {
                visible: sec.saved.length < 5
                title: "城市名称"
                SetField {
                    id: field
                    width: 296
                    placeholder: "输入城市名称搜索"
                    placeholderTextColor: SetPal.c("#e6e6e6", "#5a5a5a")
                    onTextEdited: { sec.pickedResult = -1; search.restart() }
                    onAccepted: { search.stop(); sec.s.controller.searchCity(text); drop.open() }
                    Timer { id: search; interval: 450; onTriggered: if (field.text.trim().length >= 2) { sec.s.controller.searchCity(field.text); drop.open() } }
                    C.Popup {
                        id: drop
                        y: field.height + 4
                        width: field.width + 38
                        padding: 4
                        visible: false
                        background: Rectangle { radius: 8; color: SetPal.c("#1b1b1b", "#f8f8f8"); border.color: SetPal.c("#3c3c3c", "#d2d2d2") }
                        contentItem: Column {
                            SetText { visible: sec.s.controller.searching; x: 8; height: 24; verticalAlignment: Text.AlignVCenter; px: 12; color: SetPal.weak; text: "正在搜索城市…" }
                            SetText { visible: !sec.s.controller.searching && sec.s.controller.cityResults.length === 0; x: 8; height: 24; verticalAlignment: Text.AlignVCenter; px: 12; color: SetPal.weak
                                      text: sec.s.controller.searchError !== "" ? sec.s.controller.searchError : "未找到城市，试试去掉「市」「县」或用英文名" }
                            Repeater {
                                model: sec.s.controller.cityResults
                                Rectangle {
                                    required property var modelData
                                    required property int index
                                    width: drop.width - 8; height: 26; radius: 4
                                    color: rh.hovered || sec.pickedResult === index ? SetPal.button : "transparent"
                                    SetText { x: 8; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 16; px: 12.5
                                              text: parent.modelData.name + (parent.modelData.label ? "  ·  " + parent.modelData.label : "") }
                                    HoverHandler { id: rh; cursorShape: Qt.PointingHandCursor }
                                    TapHandler { onTapped: { sec.pickedResult = parent.index; field.text = parent.modelData.name; drop.close() } }
                                }
                            }
                        }
                    }
                }
                SetButton { // the ⌄ that opens the list again
                    minWidth: 30; fixedHeight: 32; text: "⌄"; px: 15
                    onClicked: { if (field.text.trim().length >= 2) sec.s.controller.searchCity(field.text); drop.open() }
                }
            }
            SetHint { visible: sec.saved.length < 5; text: "输入中英文城市名，从下拉列表选择具体地区，再点「添加」。" }
            Item { implicitHeight: 2 - 8 + 8; visible: sec.saved.length < 5 }
            Row {
                visible: sec.saved.length < 5
                spacing: 8
                readonly property var r: sec.s.controller.cityResults[sec.pickedResult]
                readonly property bool exists: !!r && sec.saved.some(c => Math.abs(c.lat - r.lat) < 0.001 && Math.abs(c.lon - r.lon) < 0.001)
                readonly property bool ready: !!r && !exists
                SetButton {
                    width: 88; fixedHeight: 32; radius: 8; px: 13
                    enabled: parent.ready
                    fill: parent.ready ? SetPal.accent : SetPal.c("#343438", "#e8ebf0")
                    ink: parent.ready ? "#ffffff" : SetPal.c("#969696", "#787878")
                    opacity: 1
                    text: "添加"
                    onClicked: sec.addPicked()
                }
                SetText { anchors.verticalCenter: parent.verticalCenter; px: 11.5; color: SetPal.weak
                          text: parent.exists ? "这个城市已经在列表里" : !parent.r ? "先从下拉列表确认具体地区" : "" }
            }
        }
        SetLabel { text: "更新与数据" }
        SetCard {
            component Info: Item {
                property string title
                property string value
                Layout.fillWidth: true
                implicitHeight: 26
                SetText { anchors.verticalCenter: parent.verticalCenter; px: 13; text: parent.title }
                SetText { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; px: 12.5; color: SetPal.weak; text: parent.value }
            }
            Info { title: "自动更新"; value: "每 15 分钟" }
            SetSeparator {}
            Info { title: "离线时"; value: "保留上次天气，温度转灰提示" }
            SetSeparator {}
            Item {
                Layout.fillWidth: true
                implicitHeight: 26
                SetText { anchors.verticalCenter: parent.verticalCenter; px: 13; text: "数据来源" }
                Row {
                    anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                    spacing: 8
                    SetText { px: 12.5; text: "Open-Meteo"; TapHandler { onTapped: Qt.openUrlExternally("https://open-meteo.com/") } }
                    SetText { px: 12.5; color: SetPal.weak; text: "·" }
                    SetText { px: 12.5; text: "CC BY 4.0"; TapHandler { onTapped: Qt.openUrlExternally("https://creativecommons.org/licenses/by/4.0/") } }
                }
            }
        }
    }
}
