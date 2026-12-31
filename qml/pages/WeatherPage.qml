// WeatherPage: Open-Meteo's weather where the user is (weather provider, card.detail): the place, what it is like
// now and the temperature in large white figures; feels like, humidity, wind, sunrise and sunset in one row; the
// next seven days as columns (glyph, high, low, the chance of rain when it is worth saying). The time under the place
// is when it was read; a read that failed, or one over an hour old, says so in the warning colour.
//   WeatherPage { card: activity }
import QtQuick
import QtQuick.Layouts
import HxUi

ColumnLayout {
    id: root
    property var card
    readonly property var detail: card.detail || ({})
    readonly property var now: detail.now || ({})
    readonly property var days: detail.days || []
    // the island has no clock running while open; "over an hour old" is judged when the page is made
    readonly property bool stale: !!detail.failed || (card.updatedAt > 0 && Date.now() - card.updatedAt > 3600 * 1000)
    readonly property string readAt: card.updatedAt > 0 ? Qt.formatTime(new Date(card.updatedAt), "hh:mm") : ""
    readonly property string weekdays: "日一二三四五六"
    spacing: Theme.space4

    function clock(ms) { return ms > 0 ? Qt.formatTime(new Date(ms), "hh:mm") : "–" }
    function dayName(i, ms) { return i === 0 ? "今天" : i === 1 ? "明天" : "周" + weekdays[new Date(ms).getDay()] }

    PageHeader {
        Layout.fillWidth: true
        icon: root.now.icon || root.card.icon || "cloud"
        title: root.detail.place || root.card.title || "天气"
        subtitle: (root.now.text ? root.now.text + " · " : "")
                  + (root.detail.failed ? "没读到新的, " + root.readAt + " 的数据"
                     : root.stale ? root.readAt + " 的数据" : root.readAt + " 更新")
        trailing: root.card.value || ""
        trailingSize: Theme.fontDisplay
    }
    Text { // the header's subtitle is 60 % white; a stale read is said again in the warning colour
        visible: root.stale
        Layout.topMargin: -Theme.space3
        text: root.detail.failed ? "网络或 Open-Meteo 暂时不可用, 下次展开再试" : "超过一小时没更新"
        color: Theme.warning
        font.pixelSize: Theme.fontCaption
    }
    RowLayout { // now: five equal cells across the page, label over value, left-aligned in each
        Layout.fillWidth: true
        spacing: Theme.space2
        Repeater {
            model: [
                { g: "thermometer", label: "体感", v: root.now.feels !== undefined ? root.now.feels + "°" : "–" },
                { g: "droplets", label: "湿度", v: root.now.humidity !== undefined ? root.now.humidity + "%" : "–" },
                { g: "wind", label: root.now.windText || "风", v: root.now.wind !== undefined ? root.now.wind + " km/h" : "–" },
                { g: "sunrise", label: "日出", v: root.clock(root.detail.sunrise) },
                { g: "sunset", label: "日落", v: root.clock(root.detail.sunset) }
            ]
            ColumnLayout {
                required property var modelData
                // equal shares: a ColumnLayout's own maximum is its widest child, so lift it or the cells stay packed
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.minimumWidth: implicitWidth
                Layout.maximumWidth: Number.POSITIVE_INFINITY
                Layout.alignment: Qt.AlignTop
                spacing: Theme.space1
                RowLayout {
                    spacing: 4
                    Icon { name: modelData.g; size: 13; color: Qt.rgba(1, 1, 1, 0.55) }
                    Text { text: modelData.label; color: Qt.rgba(1, 1, 1, 0.55); font.pixelSize: Theme.fontCaption }
                }
                Text {
                    text: modelData.v
                    color: "#ffffff"
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
            }
        }
    }
    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Qt.rgba(1, 1, 1, 0.1) }
    RowLayout { // the days ahead: seven equal columns, each centred
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.space1
        spacing: Theme.space1
        Repeater {
            model: root.days
            ColumnLayout {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.minimumWidth: implicitWidth
                Layout.maximumWidth: Number.POSITIVE_INFINITY
                Layout.alignment: Qt.AlignTop
                spacing: Theme.space1
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: root.dayName(index, modelData.date)
                    color: index === 0 ? "#ffffff" : Qt.rgba(1, 1, 1, 0.6)
                    font.pixelSize: Theme.fontCaption
                    font.weight: index === 0 ? Font.DemiBold : Font.Normal
                }
                Icon { Layout.alignment: Qt.AlignHCenter; name: modelData.icon || "cloud"; size: 18; color: "#ffffff" }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: modelData.max + "°"
                    color: "#ffffff"
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: modelData.min + "°"
                    color: Qt.rgba(1, 1, 1, 0.5)
                    font.pixelSize: Theme.fontSmall
                    font.features: { "tnum": 1 }
                }
                Text { // a chance of rain under 30 % is noise; the row keeps its height either way
                    Layout.alignment: Qt.AlignHCenter
                    text: modelData.rain >= 30 ? modelData.rain + "%" : " "
                    color: Theme.info
                    font.pixelSize: Theme.fontCaption
                    font.features: { "tnum": 1 }
                }
            }
        }
    }
}
