// ResidentRow: what the collapsed island shows when no activity is live (岛仔's resident pill, ref compact.png):
// the battery ring with its number, the time in bold, the resident items (the weather when config weather.pill is
// on, one ring per AI quota service in its brand colour) and the song-bars glyph. One line, as wide as it needs.
//   ResidentRow { battery: Hub.battery; weather: weatherCard; quota: quotaCard; time: "09:41" }
import QtQuick
import HxUi
import "island.js" as Island

Row {
    id: root
    objectName: "residentRow"
    property int battery: -1
    property var weather: null // the weather card with detail.pill (glyph + temperature)
    property var quota: null   // the aiquota card: one ring per service (items)
    property string time: ""   // "" : the clock, once a minute on the minute
    spacing: 12

    property date now: new Date()
    Timer {
        running: root.visible && root.time === ""
        repeat: true
        interval: 60000 - Date.now() % 60000 + 50
        onTriggered: {
            root.now = new Date()
            interval = 60000 - Date.now() % 60000 + 50
        }
    }
    onVisibleChanged: if (visible) now = new Date()

    // the tightest window of a service: how much of it is left (1 - used), -1 when unknown
    function restOf(s) {
        let used = -1
        for (const w of s.windows || [])
            if (w.used >= 0 && !w.reset)
                used = Math.max(used, w.used)
        return used < 0 ? -1 : Math.max(0, 1 - used)
    }
    function brandOf(s) { return s.id === "codex" ? "openai" : s.id === "claude" ? "claude" : HxBrands.brandFor(s.name || "") }
    function inkOf(s) {
        const slug = brandOf(s)
        if (s.id === "codex")
            return "#9b5cff" // OpenAI's black would vanish on the island: 岛仔 rings it in violet
        if (!slug || !HxBrands.has(slug))
            return "#3e8bff"
        const c = HxBrands.color(slug)
        return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b < 0.15 ? "#ffffff" : c
    }
    readonly property var services: quota && quota.items ? quota.items.slice(0, 3) : []

    BatteryRing {
        visible: root.battery >= 0
        percent: Math.max(0, root.battery)
        size: 20
        anchors.verticalCenter: parent.verticalCenter
    }
    Text {
        objectName: "residentTime"
        anchors.verticalCenter: parent.verticalCenter
        text: root.time !== "" ? root.time : Qt.formatTime(root.now, "hh:mm")
        color: "#ffffff"
        font.pixelSize: 17
        font.weight: Font.Bold
        font.features: { "tnum": 1 }
    }
    Row {
        visible: !!root.weather
        spacing: 4
        anchors.verticalCenter: parent.verticalCenter
        CardIcon { icon: root.weather ? root.weather.icon : ""; size: 16; glyphScale: 1; anchors.verticalCenter: parent.verticalCenter }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.weather ? root.weather.value : ""
            color: "#ffffff"
            font.pixelSize: Theme.fontBody
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
        }
    }
    Repeater {
        model: root.services
        Item {
            id: ring
            required property var modelData
            readonly property real rest: root.restOf(modelData)
            width: 24; height: 24
            anchors.verticalCenter: parent.verticalCenter
            ProgressRing {
                anchors.fill: parent
                size: 24
                thickness: 2.5
                value: ring.rest < 0 ? 1 : ring.rest
                color: root.inkOf(ring.modelData)
                trackColor: Qt.rgba(1, 1, 1, 0.16)
            }
            BrandIcon {
                anchors.centerIn: parent
                brand: root.brandOf(ring.modelData)
                name: ring.modelData.name || ""
                size: 12
                color: "#ffffff"
            }
        }
    }
    Icon {
        anchors.verticalCenter: parent.verticalCenter
        name: "audio-lines"
        size: 17
        color: "#ffffff"
    }
}
