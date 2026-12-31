// QuotaPage: the AI quota card (aiquota provider), laid out as 岛仔's quota page: a row of chips, one per service
// (its mark and name; a dot when it is nearly used up), and the chosen service below. A service with usage windows
// shows what is left as two rings (5 小时 outside, 每周 inside) with the tightest window's figure in the middle, and one
// line per window: its colour, its name, when it resets, what is left. A service with a balance (DeepSeek) shows the
// amount large with what it is made of; one with no numbers says why. The chosen service starts as the one closest
// to its limit. A window at or past alertPct turns the warning colour; used up is 用尽. Reset times count down from
// the island's clock, ticking only while the page is shown.
//   QuotaPage { card: activity }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    objectName: "quotaPage"
    property var card
    // page contract (ROUTE.md / BASELINE §2)
    readonly property real pageWidth: 419
    readonly property real pageHeight: 176 // daozai src/app.rs:3370
    readonly property string pageTitle: "AI"
    readonly property string pageTitleAccent: "额度"
    readonly property color pageTitleAccentColor: "#76c497" // daozai src/theme.rs:21 SOFT_GREEN
    readonly property var headerActions: [{ "text": "刷新", "action": "quota.refresh" }]
    property real now: Date.now()
    readonly property var services: card.items || []
    // the service shown: the one the user picked, else the one nearest its limit
    property string picked: ""
    readonly property int shownIndex: {
        for (let i = 0; i < services.length; ++i)
            if (services[i].id === picked)
                return i
        let best = 0, most = -2
        for (let i = 0; i < services.length; ++i) {
            const u = usedMost(services[i])
            if (u > most) { most = u; best = i }
        }
        return best
    }
    readonly property var shown: services.length ? services[shownIndex] : ({})
    readonly property var windows: (shown.windows || []).slice(0, 3)
    readonly property real hot: (shown.alertPct || 80) / 100
    readonly property color dim: Qt.rgba(1, 1, 1, 0.55)
    readonly property color faint: Qt.rgba(1, 1, 1, 0.4)
    // three chips to a row as 岛仔 does; more page sideways with the arrows
    readonly property int perRow: 3
    readonly property int chipPage: Math.floor(shownIndex / perRow)
    property int pageShift: 0
    readonly property int chipStart: Math.max(0, Math.min(services.length - 1, (chipPage + pageShift) * perRow))
    spacing: Theme.space3

    Timer {
        interval: 30000
        repeat: true
        running: root.visible
        onTriggered: root.now = Date.now()
    }
    onVisibleChanged: if (visible) now = Date.now()
    onShownIndexChanged: pageShift = 0

    function usedMost(s) {
        let m = s.alert ? 1 : -1
        for (const w of s.windows || [])
            if (w.used >= 0 && !w.reset)
                m = Math.max(m, w.used)
        return m
    }
    function remain(w) { return w.reset ? 1 : w.used >= 0 ? Math.max(0, 1 - w.used) : -1 }
    function warm(w) { return w.used >= 0 && !w.reset && w.used >= hot }
    function leftText(w) {
        const l = remain(w)
        return l < 0 ? "–" : l <= 0 ? "用尽" : Math.round(l * 100) + "%"
    }
    // the mark for a service: Claude Code is Claude's, Codex OpenAI's; an unknown one gets HX-UI-Qt's letter tile
    function brandOf(s) { return s.id === "codex" ? "openai" : s.id === "claude" ? "claude" : "" }
    function inkOf(s) {
        const slug = brandOf(s) || HxBrands.brandFor(s.name || "")
        if (!slug || !HxBrands.has(slug))
            return Theme.brand
        const c = HxBrands.color(slug)
        return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b < 0.15 ? "#ffffff" : c // OpenAI's black on the black island
    }
    function two(n) { return String(n).padStart(2, "0") }
    function resetText(w) {
        if (w.reset)
            return "已重置"
        if (!(w.resetsAt > 0))
            return "重置时间未知"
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
        const hm = two(t.getHours()) + ":" + two(t.getMinutes())
        return t.toDateString() === new Date(now).toDateString() ? hm + " 更新" : (t.getMonth() + 1) + " 月 " + t.getDate() + " 日更新"
    }

    PageHeader {
        Layout.fillWidth: true
        icon: Island.glyph(root.card)
        tint: root.card.urgency >= 1 ? Theme.warning : "#ffffff"
        title: root.card.title || "AI 额度"
        subtitle: root.card.urgency >= 1 && root.card.value ? root.card.value : root.card.subtitle || ""
    }

    RowLayout { // the chips; the arrows only when there are more than three services
        Layout.fillWidth: true
        visible: root.services.length > 1
        spacing: Theme.space1
        Repeater {
            model: root.services.length > root.perRow ? [-1] : []
            Icon {
                required property var modelData
                name: "chevron-left"; size: 16
                color: root.chipStart > 0 ? root.dim : Qt.rgba(1, 1, 1, 0.15)
                MouseArea { anchors.fill: parent; anchors.margins: -4; onClicked: if (root.chipStart > 0) root.pageShift-- }
            }
        }
        Repeater {
            model: root.services.slice(root.chipStart, root.chipStart + root.perRow)
            Rectangle {
                id: chip
                objectName: "quotaChip"
                required property var modelData
                required property int index
                readonly property bool on: root.chipStart + index === root.shownIndex
                readonly property color ink: root.inkOf(modelData)
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.minimumWidth: 0
                Layout.maximumWidth: 150
                implicitHeight: 26
                radius: height / 2
                color: on ? Qt.rgba(ink.r, ink.g, ink.b, 0.2) : "#161618"
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.space2
                    anchors.rightMargin: Theme.space2
                    spacing: 5
                    BrandIcon {
                        brand: root.brandOf(chip.modelData)
                        name: chip.modelData.name || ""
                        size: 14
                        colored: true
                    }
                    Text {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: chip.modelData.name || ""
                        color: chip.on ? "#ffffff" : root.dim
                        font.pixelSize: Theme.fontCaption
                        font.weight: chip.on ? Font.DemiBold : Font.Normal
                        elide: Text.ElideRight
                    }
                    Rectangle { // nearly used up
                        visible: root.usedMost(chip.modelData) >= (chip.modelData.alertPct || 80) / 100
                        implicitWidth: 6; implicitHeight: 6; radius: 3
                        color: Theme.warning
                    }
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.picked = chip.modelData.id }
            }
        }
        Item { Layout.fillWidth: true; visible: root.services.length < root.perRow } // two chips keep their size
        Repeater {
            model: root.services.length > root.perRow ? [1] : []
            Icon {
                required property var modelData
                readonly property bool more: root.chipStart + root.perRow < root.services.length
                name: "chevron-right"; size: 16
                color: more ? root.dim : Qt.rgba(1, 1, 1, 0.15)
                MouseArea { anchors.fill: parent; anchors.margins: -4; onClicked: if (parent.more) root.pageShift++ }
            }
        }
    }

    RowLayout { // the chosen service: the rings (or its mark) on the left, its windows or balance on the right
        Layout.fillWidth: true
        visible: root.services.length > 0
        spacing: Theme.space4

        Item {
            id: dial
            readonly property color ink: root.inkOf(root.shown)
            readonly property color inner: Qt.rgba(ink.r, ink.g, ink.b, 0.55) // the second window, a step back
            readonly property bool rings: root.windows.length > 0
            // the window closest to its limit gives the figure in the middle
            readonly property var tight: {
                let t = null
                for (const w of root.windows)
                    if (root.remain(w) >= 0 && (!t || root.remain(w) < root.remain(t)))
                        t = w
                return t
            }
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: 84
            implicitHeight: 84
            ProgressRing {
                objectName: "quotaRing"
                visible: dial.rings
                anchors.centerIn: parent
                size: 84; thickness: 7
                value: root.windows.length ? Math.max(0, root.remain(root.windows[0])) : 0
                color: root.windows.length && root.warm(root.windows[0]) ? Theme.warning : dial.ink
                // used up: the empty ring is drawn in the warning colour, so it does not read as "no data"
                trackColor: root.windows.length && root.remain(root.windows[0]) === 0 ? Theme.warningSoft : Qt.rgba(1, 1, 1, 0.12)
            }
            ProgressRing {
                visible: root.windows.length > 1
                anchors.centerIn: parent
                size: 64; thickness: 6
                value: root.windows.length > 1 ? Math.max(0, root.remain(root.windows[1])) : 0
                color: root.windows.length > 1 && root.warm(root.windows[1]) ? Theme.warning : dial.inner
                trackColor: root.windows.length > 1 && root.remain(root.windows[1]) === 0 ? Theme.warningSoft : Qt.rgba(1, 1, 1, 0.12)
            }
            Text {
                visible: dial.rings
                anchors.centerIn: parent
                width: 48
                horizontalAlignment: Text.AlignHCenter
                text: dial.tight ? root.leftText(dial.tight) : "–"
                color: dial.tight && root.warm(dial.tight) ? Theme.warning : "#ffffff"
                font.pixelSize: text.length > 3 ? Theme.fontLarge : Theme.fontStat
                font.weight: Font.DemiBold
                font.features: { "tnum": 1 }
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: Theme.fontCaption
            }
            Rectangle { // a balance or no numbers: the service's mark on a quiet disc
                visible: !dial.rings
                anchors.centerIn: parent
                width: 72; height: 72; radius: 36
                color: "#161618"
                BrandIcon {
                    anchors.centerIn: parent
                    brand: root.brandOf(root.shown)
                    name: root.shown.name || ""
                    size: 36
                    colored: true
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            spacing: Theme.space2

            RowLayout { // name, plan and model; when it was read on the right
                Layout.fillWidth: true
                spacing: Theme.space2
                Text {
                    objectName: "quotaName"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: {
                        const s = root.shown
                        const bits = [s.name || ""]
                        if (s.plan)
                            bits.push(String(s.plan).toUpperCase())
                        if (s.model)
                            bits.push(s.model)
                        return bits.join(" · ")
                    }
                    color: "#ffffff"
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    Layout.maximumWidth: root.width * 0.3
                    visible: text !== ""
                    text: root.windows.length ? "剩余" : ""
                    color: root.faint
                    font.pixelSize: Theme.fontCaption
                    elide: Text.ElideRight
                }
            }

            Repeater { // one line per window: colour, name and reset time, what is left
                model: root.windows
                RowLayout {
                    id: win
                    objectName: "quotaWindow"
                    required property var modelData
                    required property int index
                    readonly property bool hotNow: root.warm(modelData)
                    Layout.fillWidth: true
                    spacing: Theme.space2
                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: 5
                        implicitWidth: 6; implicitHeight: 6; radius: 3
                        color: win.hotNow ? Theme.warning : win.index === 0 ? dial.ink : dial.inner
                        opacity: win.index < 2 ? 1 : 0.4
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 1
                        Text {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            text: win.modelData.label || ""
                            color: "#ffffff"
                            font.pixelSize: Theme.fontSmall
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            text: root.resetText(win.modelData)
                            color: root.dim
                            font.pixelSize: Theme.fontCaption
                            font.features: { "tnum": 1 }
                            elide: Text.ElideRight
                        }
                    }
                    Text {
                        Layout.alignment: Qt.AlignVCenter
                        Layout.maximumWidth: 72
                        horizontalAlignment: Text.AlignRight
                        text: root.leftText(win.modelData)
                        color: win.hotNow ? Theme.warning : "#ffffff"
                        font.pixelSize: Theme.fontStat
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                }
            }

            ColumnLayout { // a balance: the amount large, what it is made of below
                Layout.fillWidth: true
                visible: !!root.shown.balance
                spacing: 1
                Text {
                    Layout.fillWidth: true
                    text: root.shown.alert ? "余额不可用" : "可用余额"
                    color: root.dim
                    font.pixelSize: Theme.fontCaption
                    elide: Text.ElideRight
                }
                Text {
                    objectName: "quotaBalance"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: root.shown.balance || ""
                    color: root.shown.alert ? Theme.warning : "#ffffff"
                    font.pixelSize: Theme.fontStat
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                }
            }

            Text { // what the numbers are made of (a balance), or why there are none
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                visible: text !== ""
                text: root.shown.note || ""
                color: root.dim
                font.pixelSize: Theme.fontCaption
                wrapMode: Text.WrapAnywhere
                maximumLineCount: root.windows.length || root.shown.balance ? 1 : 3
                elide: Text.ElideRight
            }

            Text {
                Layout.fillWidth: true
                visible: text !== ""
                text: root.updatedText(root.shown.updatedAt)
                color: root.faint
                font.pixelSize: Theme.fontCaption
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
    }
}
