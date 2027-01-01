// WeatherResident: the weather card as a resident item of the compact pill, as 岛仔's `🌧 9°`: the weather's glyph
// in colour and the temperature, bold.
//   WeatherResident { card: weatherCard; size: 20 }
import QtQuick

Row {
    id: root
    property var card: null
    property int size: 20 // the glyph; the figure is a little smaller than it
    readonly property var now: card && card.detail && card.detail.now ? card.detail.now : ({})
    spacing: 4

    WeatherGlyph {
        anchors.verticalCenter: parent.verticalCenter
        name: root.now.icon || (root.card && root.card.icon) || "cloud"
        size: root.size
    }
    Text {
        objectName: "weatherResident"
        anchors.verticalCenter: parent.verticalCenter
        text: root.now.temp !== undefined && root.now.temp !== null ? Math.round(root.now.temp) + "°" : (root.card && root.card.value) || ""
        color: "#ffffff"
        font.pixelSize: Math.round(root.size * 0.85)
        font.weight: Font.Bold
        font.features: { "tnum": 1 }
    }
}
