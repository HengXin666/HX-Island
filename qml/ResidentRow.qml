// ResidentRow: what the collapsed island shows when no activity is live (岛仔's resident pill, ref compact.png, a 2x
// shot of a 250 x 30 pill): the battery ring with its number, the time big and bold, the resident items (the weather's
// glyph and temperature when config weather.pill is on, WeatherResident; one thick ring per AI quota service in its
// brand colour with its mark inside, QuotaResident) and the resting song bars. 岛仔's proportions (ring 0.93 of the pill,
// battery 0.63, digits 0.37, gaps 0.5 / 0.22) scaled by 1.25 to our taller strip (the panel's 36 px pill hanging from
// the top edge, 43 high in a 50 px panel), so it keeps inside the panel strip and never covers the panel.
//   ResidentRow { battery: Hub.battery; weather: weatherCard; quota: quotaCard; time: "09:41" }
import QtQuick
import HxUi

Row {
    id: root
    objectName: "residentRow"
    property int battery: -1
    property var weather: null // the weather card with detail.pill (glyph + temperature)
    property var quota: null   // the aiquota card: one ring per service (items)
    property string time: ""   // "" : the clock, once a minute on the minute
    spacing: 17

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

    BatteryRing {
        visible: root.battery >= 0
        percent: Math.max(0, root.battery)
        size: 24
        anchors.verticalCenter: parent.verticalCenter
    }
    Text {
        objectName: "residentTime"
        anchors.verticalCenter: parent.verticalCenter
        text: root.time !== "" ? root.time : Qt.formatTime(root.now, "hh:mm")
        color: "#ffffff"
        font.pixelSize: 20
        font.weight: Font.Bold
        font.features: { "tnum": 1 }
    }
    WeatherResident {
        visible: !!root.weather
        anchors.verticalCenter: parent.verticalCenter
        card: root.weather
        size: 21
    }
    QuotaResident {
        objectName: "residentQuota"
        visible: services.length > 0
        anchors.verticalCenter: parent.verticalCenter
        card: root.quota
        size: 35
    }
    Row { // the song bars as 岛仔 draws them resting: five round white bars, tall short tall middle short
        objectName: "residentBars"
        anchors.verticalCenter: parent.verticalCenter
        spacing: 3
        Repeater {
            model: [1, 0.5, 0.85, 0.62, 0.36]
            Rectangle {
                required property real modelData
                anchors.verticalCenter: parent.verticalCenter
                width: 3
                height: Math.round(13 * modelData)
                radius: 1.5
                color: "#ffffff"
            }
        }
    }
}
