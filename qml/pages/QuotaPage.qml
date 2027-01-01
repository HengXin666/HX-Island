// QuotaPage: the AI 额度 page, as 岛仔's quota page in the island's 440x110 content area. On top, one chip per service
// (the shown one in its colour; ‹ › when there are more than fit) and when it was read. Below, for the shown service:
//   windows  its mark in two rings of its colour (5 小时 outside, 每周 inside) on the left; its name and plan, then one
//            line per window (a dot, its name, when it resets) in the middle; what is left, large, on the right
//   balance  its mark on a white disc; 可用余额 with the amount large; 充值 / 赠送 on the right (DeepSeek)
//   neither  its mark and why there are no numbers
// The service shown first is the one nearest its limit. A window at or past alertPct turns the warning colour; used up
// is 用尽. Reset times count down from the island's clock, ticking only while the page is shown.
//   QuotaPage { card: activity }
import QtQuick
import HxUi

Item {
    id: root
    objectName: "quotaPage"
    implicitWidth: 440 // the island's content area; the frame sizes the page to it
    implicitHeight: 110
    property var card
    readonly property var titleParts: ["AI", "额度"]
    readonly property color accent: "#34c759"
    property real now: Date.now()
    readonly property var services: card && card.items ? card.items : []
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
    readonly property bool hasBalance: !!shown.balance
    // what a balance is made of: "充值 ¥80.00 · 赠送 ¥6.40" as label / value pairs
    readonly property var parts: {
        if (!hasBalance || !shown.note)
            return []
        const out = []
        for (const bit of String(shown.note).split("·")) {
            const m = bit.trim().match(/^(\S+)\s+(.+)$/)
            if (!m)
                return []
            out.push({ l: m[1], v: m[2] })
        }
        return out.slice(0, 3)
    }
    readonly property int perRow: 3
    property int chipShift: 0
    readonly property int chipStart: Math.max(0, Math.min(Math.max(0, services.length - perRow),
                                                          Math.floor(shownIndex / perRow) * perRow + chipShift * perRow))
    readonly property color grey: "#8e8e93"

    Timer {
        interval: 30000
        repeat: true
        running: root.visible
        onTriggered: root.now = Date.now()
    }
    onVisibleChanged: if (visible) now = Date.now()
    onShownIndexChanged: chipShift = 0

    function usedMost(s) {
        let m = s.alert ? 1 : -1
        for (const w of s.windows || [])
            if (w.used >= 0 && !w.reset)
                m = Math.max(m, w.used)
        return m
    }
    function leftText(w) { const l = mark.remain(w); return l < 0 ? "–" : l <= 0 ? "用尽" : Math.round(l * 100) + "%" }
    function two(n) { return String(n).padStart(2, "0") }
    function resetText(w) {
        if (w.reset)
            return "已重置"
        if (!(w.resetsAt > 0))
            return "重置时间未知"
        const d = w.resetsAt - now
        if (d <= 0)
            return "已重置"
        const t = new Date(w.resetsAt), hm = two(t.getHours()) + ":" + two(t.getMinutes())
        if (d < 3600 * 1000)
            return Math.ceil(d / 60000) + " 分钟后重置"
        if (t.toDateString() === new Date(now).toDateString())
            return "今天 " + hm + " 重置"
        return (t.getMonth() + 1) + "月" + t.getDate() + "日 " + hm + " 重置"
    }
    function updatedText(ms) {
        if (!(ms > 0))
            return ""
        const t = new Date(ms)
        return t.toDateString() === new Date(now).toDateString() ? two(t.getHours()) + ":" + two(t.getMinutes()) + " 更新"
             : (t.getMonth() + 1) + "月" + t.getDate() + "日更新"
    }

    // ---- the chips ----
    Row {
        id: chips
        height: 22
        spacing: 4
        Repeater {
            model: root.services.length > root.perRow ? [0] : []
            Icon {
                required property var modelData
                anchors.verticalCenter: parent.verticalCenter
                name: "chevron-left"; size: 14; strokeWidth: 2.4
                color: root.chipStart > 0 ? "#c7c7cc" : "#3a3a3c"
                MouseArea { anchors.fill: parent; anchors.margins: -4; onClicked: if (root.chipStart > 0) root.chipShift-- }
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
                readonly property bool nearly: !on && root.usedMost(modelData) >= (modelData.alertPct || 80) / 100
                width: Math.min(label.implicitWidth, 104) + 22 + (nearly ? 6 : 0)
                height: 22
                radius: 11
                color: on ? Qt.rgba(mark.ink.r, mark.ink.g, mark.ink.b, 0.22) : "transparent"
                Text {
                    id: label
                    x: 11
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, 104)
                    text: chip.modelData.name || ""
                    color: chip.on ? Qt.lighter(mark.ink, 1.35) : root.grey
                    font.pixelSize: 12
                    font.weight: chip.on ? Font.DemiBold : Font.Normal
                    elide: Text.ElideRight
                }
                Rectangle { // nearly used up
                    visible: chip.nearly
                    x: parent.width - 13
                    anchors.verticalCenter: parent.verticalCenter
                    width: 6; height: 6; radius: 3
                    color: Theme.warning
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.picked = chip.modelData.id }
            }
        }
        Repeater {
            model: root.services.length > root.perRow ? [0] : []
            Icon {
                required property var modelData
                readonly property bool more: root.chipStart + root.perRow < root.services.length
                anchors.verticalCenter: parent.verticalCenter
                name: "chevron-right"; size: 14; strokeWidth: 2.4
                color: more ? "#c7c7cc" : "#3a3a3c"
                MouseArea { anchors.fill: parent; anchors.margins: -4; onClicked: if (parent.more) root.chipShift++ }
            }
        }
    }
    Text { // when it was read
        anchors.right: parent.right
        anchors.verticalCenter: chips.verticalCenter
        width: Math.min(implicitWidth, Math.max(0, root.width - chips.width - 12))
        horizontalAlignment: Text.AlignRight
        visible: !root.hasBalance // a balance says it under the amount
        text: root.updatedText(root.shown.updatedAt)
        color: root.grey
        font.pixelSize: 11
        font.features: { "tnum": 1 }
        elide: Text.ElideLeft
    }

    // ---- the shown service ----
    Item {
        id: body
        visible: root.services.length > 0
        y: 28
        width: parent.width
        height: parent.height - y

        QuotaMark {
            id: mark
            visible: root.windows.length > 0
            x: 4
            anchors.verticalCenter: parent.verticalCenter
            service: root.shown
            size: 78
            dual: true
        }
        Rectangle { // a balance, or no numbers: the mark on a disc
            visible: root.windows.length === 0
            x: 8
            anchors.verticalCenter: parent.verticalCenter
            width: 66; height: 66; radius: 33
            // a balance: 岛仔's pale disc in the service's colour
            color: root.hasBalance ? Qt.rgba(0.88 + 0.12 * mark.ink.r, 0.88 + 0.12 * mark.ink.g, 0.88 + 0.12 * mark.ink.b, 1) : "#2c2c2e"
            BrandIcon {
                anchors.centerIn: parent
                brand: mark.brand
                name: root.shown.name || ""
                size: 38
                colored: root.hasBalance
                color: "#ffffff"
            }
        }

        Column { // windows: name and plan, then a line per window
            id: mid
            visible: root.windows.length > 0
            x: 98
            width: parent.width - x - 86
            anchors.verticalCenter: parent.verticalCenter
            readonly property bool tight: root.windows.length > 2
            spacing: 2
            Text {
                objectName: "quotaName"
                width: parent.width + 86
                text: {
                    const s = root.shown, bits = [s.name || ""]
                    if (s.plan)
                        bits.push(/[A-Z]/.test(s.plan) ? s.plan : String(s.plan).toUpperCase()) // "plus" as PLUS, "AI Pro" as it is
                    return bits.join(" · ")
                }
                color: "#ffffff"
                font.pixelSize: 14
                font.weight: Font.Bold
                elide: Text.ElideRight
            }
            Repeater {
                model: root.windows
                Item {
                    id: win
                    objectName: "quotaWindow"
                    required property var modelData
                    required property int index
                    width: mid.width
                    height: mid.tight ? 18 : 25
                    Rectangle {
                        x: 0; y: 5
                        width: 6; height: 6; radius: 3
                        color: mark.warm(win.modelData) ? Theme.warning : mark.ink
                        opacity: win.index < 2 ? 1 : 0.45
                    }
                    Text {
                        id: winName
                        x: 11
                        width: Math.min(implicitWidth, parent.width - x)
                        text: win.modelData.label || ""
                        color: "#ffffff"
                        font.pixelSize: 13
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }
                    Text { // when it resets: under the name, or after it when three windows share the room
                        x: mid.tight ? winName.x + winName.width + 6 : 11
                        y: mid.tight ? 1 : 13
                        width: parent.width - x
                        text: root.resetText(win.modelData)
                        color: root.grey
                        font.pixelSize: 11
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                    Text { // what is left, on the right
                        x: mid.width + 4
                        width: 82
                        height: parent.height
                        verticalAlignment: Text.AlignVCenter
                        horizontalAlignment: Text.AlignRight
                        text: root.leftText(win.modelData)
                        color: mark.warm(win.modelData) || mark.remain(win.modelData) === 0 ? Theme.warning : "#ffffff"
                        font.pixelSize: mid.tight ? 17 : 24
                        font.weight: Font.Bold
                        font.features: { "tnum": 1 }
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: 12
                    }
                }
            }
        }
        Text {
            visible: root.windows.length > 0
            anchors.right: parent.right
            y: mid.y + 2
            text: "剩余"
            color: root.grey
            font.pixelSize: 11
        }

        Column { // a balance, or why there are no numbers
            visible: root.windows.length === 0
            x: 90
            width: parent.width - x - (root.parts.length ? 118 : 0)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 1
            Text {
                width: parent.width
                text: root.hasBalance ? (root.shown.alert ? "余额不可用" : "可用余额") : (root.shown.name || "")
                color: root.hasBalance ? root.grey : "#ffffff"
                font.pixelSize: root.hasBalance ? 12 : 14
                font.weight: root.hasBalance ? Font.Normal : Font.Bold
                elide: Text.ElideRight
            }
            Text {
                objectName: "quotaBalance"
                visible: root.hasBalance
                width: parent.width
                height: 34
                verticalAlignment: Text.AlignVCenter
                text: root.shown.balance || ""
                color: root.shown.alert ? Theme.warning : "#ffffff"
                font.pixelSize: 28
                font.weight: Font.Bold
                font.features: { "tnum": 1 }
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 14
                elide: Text.ElideRight
            }
            Text { // the note: why there are no numbers, a balance's make-up that did not split, or when it was read
                width: parent.width
                visible: text !== ""
                text: root.hasBalance && root.parts.length ? root.updatedText(root.shown.updatedAt) : root.shown.note || ""
                color: root.grey
                font.pixelSize: 12
                wrapMode: Text.WrapAnywhere
                maximumLineCount: root.hasBalance ? 1 : 3
                elide: Text.ElideRight
            }
        }
        Column { // 充值 / 赠送
            visible: root.parts.length > 0
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 110
            spacing: 10
            Repeater {
                model: root.parts
                Item {
                    required property var modelData
                    width: 110; height: 16
                    Text { text: modelData.l; color: root.grey; font.pixelSize: 12 }
                    Text {
                        anchors.right: parent.right
                        width: 80
                        horizontalAlignment: Text.AlignRight
                        text: modelData.v
                        color: "#ffffff"
                        font.pixelSize: 13
                        font.weight: Font.Bold
                        font.features: { "tnum": 1 }
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: 9
                    }
                }
            }
        }
    }
}
