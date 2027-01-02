// CompactSlot: one part of the compact island for a card, as the iPhone call and music pills: `leading` is the album
// art or the island's face, `label` the activity's glyph and a few words (♪ title, 需要授权, 该喝水啦, 正在听写),
// `trailing` the live part (song bars, recording level, progress ring), `minimal` the glyph alone for the bubble.
//   CompactSlot { card: activity; role: "trailing"; level: card.level }
import QtQuick
import HxUi
import "island.js" as Island

Item {
    id: root
    property var card: null
    property string role: "leading"
    property QtObject audio: null // AudioLevels: a playing song's bars
    property QtObject palette: null // ArtPalette: the bars take the album art's first colour
    property bool shown: true     // on screen: the bars ask for levels only then
    readonly property string kind: Island.template(card)
    readonly property color accent: Theme.brand
    readonly property color tint: kind === "approval" ? (Island.highRisk(card) ? "#ff5a5a" : Theme.warning)
                                 : kind === "voice" ? "#ff5a5a" : kind === "reminder" ? accent : "#ffffff"
    readonly property var speed: card ? Island.speeds(card.value) : null
    property real maxWidth: 1e6 // label: the room the pill leaves it; the words elide past it
    // label: how wide it would like to be (the pill sizes itself from this, not from the elided width)
    readonly property real naturalWidth: loader.item ? (loader.item.natural !== undefined ? loader.item.natural : loader.item.implicitWidth) : 0
    implicitWidth: loader.item ? loader.item.implicitWidth : 0
    // "Codex 5 小时剩 14%" → { head: "Codex 5h", tail: "14%" }; "Claude Code 每周已用尽" → { head: "Claude Code 周", tail: "已用尽" }
    // (the aiquota provider's value; 岛仔 names the windows 5h / 周 where room is short, quota_ui.rs display_label)
    function quotaParts(text) {
        let s = String(text || "").trim(), tail = ""
        const m = s.match(/^(.*?)\s*(?:剩余?\s*)?((?:<\s*)?\d+(?:\.\d+)?\s*%|已用尽)$/)
        if (m) { s = m[1]; tail = m[2].replace(/\s+/g, ""); if (tail.endsWith("%")) tail = "剩" + tail }
        s = s.replace(/\s*剩余?$/, "").replace(/(\d+)\s*小时/g, "$1h").replace(/每周|本周/g, "周").replace(/每日|今日/g, "日")
             .replace(/\s*(Total credits|Credits)$/i, "").trim()
        return { head: s, tail: tail }
    }
    implicitHeight: 22

    Loader {
        id: loader
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: root.role === "trailing" ? parent.right : undefined
        anchors.horizontalCenter: root.role === "minimal" ? parent.horizontalCenter : undefined
        sourceComponent: !root.card ? null : root.role === "label" ? (Island.liveLabel(root.card) !== "" ? label : null)
                       : root.role !== "trailing" ? icon
                       : root.kind === "media" ? bars
                       : root.kind === "voice" ? level
                       : root.kind === "progress" && root.card.provider === "agenda" ? focus // the focus run: ring + mm:ss
                       : (root.kind === "progress" || root.kind === "quota") && root.card.progress >= 0 ? ring
                       : root.kind === "approval" || root.kind === "reminder" || root.kind === "otp" ? null // the label says it all
                       : root.kind === "notify" ? notifyPill
                       : root.card.value ? value : null
    }
    Component {
        id: icon
        CardIcon {
            icon: root.role === "leading" ? Island.lead(root.card) : Island.glyph(root.card)
            size: picture ? 22 : 19
            radius: 6
            tint: root.tint
        }
    }
    Component {
        id: bars
        AudioBars {
            audio: root.audio
            source: root.card.id || ""
            playing: !!root.card.active
            shown: root.shown
            barWidth: 3; maxHeight: 15
            readonly property var art: root.palette ? root.palette.colors(root.card.icon || "") : []
            color: art.length ? art[0] : root.accent
        }
    }
    Component {
        id: level
        VoiceLevel {
            level: root.card.level
            bars: 9; barWidth: 2; maxHeight: 16
        }
    }
    Component {
        id: label
        Row {
            id: labelRow
            spacing: 5
            // AI quota (#171): "Codex 5 小时剩 14%" said as 岛仔's short form "Codex 5h 14%", and the percentage is its
            // own text that never elides: only the account's name gives way when the pill is narrow
            readonly property bool quota: root.kind === "quota"
            readonly property var parts: quota ? root.quotaParts(Island.liveLabel(root.card)) : null
            readonly property real tailW: parts && parts.tail !== "" ? tail.implicitWidth + 4 : 0
            readonly property real natural: 14 + spacing + words.implicitWidth + tailW
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: Island.liveGlyph(root.card)
                size: 14
                color: root.kind === "media" ? root.accent : root.tint
            }
            Text {
                id: words
                anchors.verticalCenter: parent.verticalCenter
                text: labelRow.parts ? labelRow.parts.head : Island.liveLabel(root.card)
                color: root.kind === "approval" ? root.tint : "#ffffff"
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                maximumLineCount: 1
                width: Math.max(0, Math.min(implicitWidth, 240 - labelRow.tailW, root.maxWidth - 19 - labelRow.tailW))
            }
            Text {
                id: tail
                objectName: "quotaPercent"
                visible: labelRow.tailW > 0
                anchors.verticalCenter: parent.verticalCenter
                text: labelRow.parts ? labelRow.parts.tail : ""
                color: root.card && root.card.urgency >= 1 ? Theme.warning : "#ffffff"
                font.pixelSize: Theme.fontSmall
                font.weight: Font.Bold
                font.features: { "tnum": 1 }
            }
        }
    }
    Component {
        id: focus
        FocusPill { card: root.card; shown: root.shown }
    }
    Component {
        id: notifyPill
        NotifyPill { card: root.card }
    }
    Component {
        id: ring
        // quota: what is left (as its page), in the warning colour once it is nearly used up
        ProgressRing {
            readonly property bool quota: root.kind === "quota"
            value: quota ? Math.max(0, 1 - root.card.progress) : root.card.progress
            size: 18
            color: quota && root.card.urgency >= 1 ? Theme.warning : root.accent
        }
    }
    Component {
        id: value
        Text {
            text: root.speed ? "↑" + root.speed.up.replace(" MB/s", "").replace(" KB/s", "K") + " ↓" + root.speed.down
                             : root.card.value
            color: root.accent
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
            width: Math.min(implicitWidth, 130)
        }
    }
}
