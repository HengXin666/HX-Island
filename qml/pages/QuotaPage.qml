// QuotaPage: the AI quota card (aiquota provider): one block per service, its name and plan, then one thin bar per
// usage window (5 小时, 每周) with the percent used and when it resets; an API balance (DeepSeek) on the right; a
// note in grey when a service gives no numbers. Bars turn the warning colour from the row's alertPct up. Reset times
// count down from the island's clock, ticking only while the page is shown.
//   QuotaPage { card: activity }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    objectName: "quotaPage"
    property var card
    property real now: Date.now()
    spacing: Theme.space3

    Timer {
        interval: 30000
        repeat: true
        running: root.visible
        onTriggered: root.now = Date.now()
    }
    onVisibleChanged: if (visible) now = Date.now()

    function two(n) { return String(n).padStart(2, "0") }
    function resetText(w) {
        if (w.reset)
            return "已重置"
        if (!(w.resetsAt > 0))
            return ""
        const d = w.resetsAt - now
        if (d <= 0)
            return "已重置"
        const m = Math.ceil(d / 60000)
        if (m < 60)
            return m + " 分钟后重置"
        if (m < 24 * 60)
            return Math.floor(m / 60) + " 小时 " + (m % 60) + " 分后重置"
        const t = new Date(w.resetsAt)
        return (t.getMonth() + 1) + " 月 " + t.getDate() + " 日 " + two(t.getHours()) + ":" + two(t.getMinutes()) + " 重置"
    }
    function updatedText(ms) {
        if (!(ms > 0))
            return ""
        const t = new Date(ms)
        const today = new Date(now)
        const hm = two(t.getHours()) + ":" + two(t.getMinutes())
        return t.toDateString() === today.toDateString() ? hm + " 更新" : (t.getMonth() + 1) + " 月 " + t.getDate() + " 日更新"
    }

    PageHeader {
        Layout.fillWidth: true
        icon: Island.glyph(root.card)
        tint: root.card.urgency >= 1 ? Theme.warning : "#ffffff"
        title: root.card.title || "AI 额度"
        subtitle: root.card.urgency >= 1 && root.card.value ? root.card.value + " 快用完了" : root.card.subtitle || ""
    }

    Repeater {
        model: root.card.items || []
        ColumnLayout {
            id: service
            required property var modelData
            readonly property real hot: (modelData.alertPct || 80) / 100
            Layout.fillWidth: true
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.space2
                Text {
                    text: service.modelData.name || ""
                    color: "#ffffff"
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                }
                Text {
                    visible: text !== ""
                    text: (service.modelData.plan || "").toUpperCase()
                    color: Qt.rgba(1, 1, 1, 0.55)
                    font.pixelSize: Theme.fontCaption
                }
                Item { Layout.fillWidth: true }
                Text {
                    visible: text !== ""
                    text: service.modelData.balance || ""
                    color: service.modelData.alert ? Theme.warning : "#ffffff"
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
                Text {
                    visible: text !== "" && !service.modelData.balance
                    text: root.updatedText(service.modelData.updatedAt)
                    color: Qt.rgba(1, 1, 1, 0.45)
                    font.pixelSize: Theme.fontCaption
                }
            }
            Repeater {
                model: service.modelData.windows || []
                RowLayout {
                    id: win
                    required property var modelData
                    readonly property real used: Math.max(0, modelData.used)
                    readonly property bool known: modelData.used >= 0
                    readonly property bool warm: known && !modelData.reset && used >= service.hot
                    Layout.fillWidth: true
                    spacing: Theme.space2
                    Text {
                        Layout.preferredWidth: 44
                        text: win.modelData.label || ""
                        color: Qt.rgba(1, 1, 1, 0.7)
                        font.pixelSize: Theme.fontSmall
                    }
                    Rectangle {
                        objectName: "quotaBar"
                        Layout.fillWidth: true
                        implicitHeight: 5
                        radius: height / 2
                        color: Qt.rgba(1, 1, 1, 0.18)
                        Rectangle {
                            width: parent.width * Math.min(1, win.used)
                            height: parent.height
                            radius: height / 2
                            color: win.warm ? Theme.warning : "#ffffff"
                        }
                    }
                    Text {
                        Layout.preferredWidth: 36
                        horizontalAlignment: Text.AlignRight
                        text: win.known ? Math.round(win.used * 100) + "%" : "–"
                        color: win.warm ? Theme.warning : "#ffffff"
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                    }
                    Text {
                        Layout.preferredWidth: 112
                        horizontalAlignment: Text.AlignRight
                        text: root.resetText(win.modelData)
                        color: Qt.rgba(1, 1, 1, 0.55)
                        font.pixelSize: Theme.fontCaption
                        font.features: { "tnum": 1 }
                        elide: Text.ElideLeft
                    }
                }
            }
            Text {
                Layout.fillWidth: true
                visible: text !== ""
                text: service.modelData.note || ""
                color: Qt.rgba(1, 1, 1, 0.5)
                font.pixelSize: Theme.fontCaption
                wrapMode: Text.Wrap
            }
        }
    }
}
