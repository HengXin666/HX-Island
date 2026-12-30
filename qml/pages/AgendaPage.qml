// AgendaPage: today on the island: a short timeline (todos, meetings, the focus run) with the time on the left,
// a dot that is the brand colour for what is on now and next, ticks for done todos and 加入 on a meeting with a
// link; under it the focus ring with start / end and the day's water cups with +1 and undo; a field to add a todo
// in words ("15:00 写周报", "每周一三五 20:00 健身"). Everything comes from card.detail (agenda_cards.cpp).
//   AgendaPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    objectName: "agendaPage"
    property var card
    property QtObject hub
    readonly property var detail: card.detail || ({})
    readonly property var all: detail.items || []
    // what is still ahead, with the last one done just before it for context, five rows at most
    readonly property int firstOpen: all.findIndex(r => r.state !== "past")
    readonly property int from: firstOpen < 0 ? Math.max(0, all.length - 2) : Math.max(0, firstOpen - 1)
    readonly property var rows: all.slice(from, from + 5)
    readonly property int hidden: all.length - rows.length
    readonly property var focus: detail.focus || ({})
    readonly property bool focusing: focus.phase === "work" || focus.phase === "break"
    readonly property var water: detail.water || ({})
    spacing: Theme.space2

    function act(id) { if (root.hub && id) root.hub.activate(root.card.id, id) }

    PageHeader {
        Layout.fillWidth: true
        icon: Island.glyph(root.card)
        title: root.card.title || "今天"
        subtitle: root.card.subtitle || ""
    }

    Text { // nothing today
        Layout.fillWidth: true
        visible: root.all.length === 0
        text: "今天还没有安排"
        color: Qt.rgba(1, 1, 1, 0.45)
        font.pixelSize: Theme.fontBody
    }

    Repeater {
        model: root.rows
        RowLayout {
            id: row
            objectName: "agendaRow"
            required property var modelData
            readonly property bool past: modelData.state === "past"
            readonly property bool lit: modelData.state === "now" || modelData.state === "next"
            Layout.fillWidth: true
            spacing: 10
            Text {
                Layout.preferredWidth: 40
                text: row.modelData.time || ""
                color: row.lit ? "#ffffff" : Qt.rgba(1, 1, 1, row.past ? 0.35 : 0.6)
                font.pixelSize: Theme.fontSmall
                font.weight: row.lit ? Font.DemiBold : Font.Normal
                font.features: { "tnum": 1 }
            }
            Rectangle { // the timeline's dot: brand for now and next, hollow for later, dim when past
                implicitWidth: 7; implicitHeight: 7; radius: 3.5
                color: row.modelData.state === "now" ? Theme.brand : row.modelData.state === "next" ? "#ffffff" : "transparent"
                border.width: row.lit ? 0 : 1
                border.color: Qt.rgba(1, 1, 1, row.past ? 0.25 : 0.5)
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    Layout.fillWidth: true
                    text: row.modelData.title || ""
                    color: Qt.rgba(1, 1, 1, row.past || row.modelData.done ? 0.4 : 0.92)
                    font.pixelSize: Theme.fontBody
                    font.strikeout: !!row.modelData.done
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: [row.modelData.end ? row.modelData.time + " – " + row.modelData.end : "", row.modelData.sub || ""]
                          .filter(s => s !== "").join(" · ")
                    color: Qt.rgba(1, 1, 1, 0.45)
                    font.pixelSize: Theme.fontCaption
                    elide: Text.ElideRight
                }
            }
            GlyphButton { // tick a todo off (or back on)
                visible: row.modelData.kind === "todo"
                iconName: row.modelData.done ? "circle-check" : "square"
                size: 16
                color: row.modelData.done ? Theme.brand : Qt.rgba(1, 1, 1, 0.6)
                tip: row.modelData.done ? "标为未完成" : "完成"
                onClicked: root.act(row.modelData.action)
            }
            GlyphButton {
                visible: row.modelData.kind === "event" && !!row.modelData.action && !row.past
                text: "加入"
                size: Theme.fontSmall
                filled: row.modelData.state === "now" || row.modelData.state === "next"
                onClicked: root.act(row.modelData.action)
            }
        }
    }
    Text {
        visible: root.hidden > 0
        text: "还有 " + root.hidden + " 项"
        color: Qt.rgba(1, 1, 1, 0.4)
        font.pixelSize: Theme.fontCaption
    }

    RowLayout { // focus and water
        Layout.fillWidth: true
        Layout.topMargin: 2
        spacing: 8
        ProgressRing {
            objectName: "agendaFocusRing"
            value: root.focusing ? root.focus.progress : 0
            size: 18
            color: root.focus.phase === "break" ? "#ffffff" : Theme.brand
        }
        Text {
            text: root.focusing ? (root.focus.phase === "work" ? "专注中" : "休息中") + " · 到 " + root.focus.until
                                : root.focus.rounds > 0 ? "今天专注 " + root.focus.rounds + " 轮" : "番茄 " + (root.focus.workMin || 25) + "/" + (root.focus.breakMin || 5)
            color: Qt.rgba(1, 1, 1, 0.72)
            font.pixelSize: Theme.fontSmall
        }
        GlyphButton {
            text: root.focusing ? "结束" : "开始"
            size: Theme.fontSmall
            filled: !root.focusing
            onClicked: root.act(root.focusing ? "focus-stop" : "focus-start")
        }
        Item { Layout.fillWidth: true }
        Text {
            text: root.water.enabled ? "饮水 " + root.water.count + "/" + root.water.goal : "饮水提醒 关"
            color: Qt.rgba(1, 1, 1, root.water.enabled ? 0.72 : 0.4)
            font.pixelSize: Theme.fontSmall
            font.features: { "tnum": 1 }
            TapHandler { onTapped: root.act("water-toggle") }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
        GlyphButton {
            visible: !!root.water.enabled
            iconName: "plus"; size: 15
            tip: "喝了一杯"
            onClicked: root.act("water-drink")
        }
        GlyphButton {
            visible: !!root.water.enabled && root.water.count > 0
            iconName: "rotate-ccw"; size: 14
            color: Qt.rgba(1, 1, 1, 0.6)
            tip: "撤销上一杯"
            onClicked: root.act("water-undo")
        }
    }

    TextField {
        id: field
        objectName: "agendaField"
        Layout.fillWidth: true
        Layout.topMargin: 2
        size: "sm"
        iconName: "plus"
        placeholderText: root.detail.placeholder || "15:00 写周报"
        error: (root.detail.error || "") !== ""
        Accessible.name: "加待办"
        onAccepted: {
            if (text.trim() === "" || !root.hub)
                return
            root.hub.answer(root.card.id, text)
            Qt.callLater(() => { if (!root.detail.error) field.text = "" }) // a mistake stays to be fixed
        }
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: root.detail.error || root.detail.calendarError || ""
        color: root.detail.error ? "#ff8a8a" : Qt.rgba(1, 1, 1, 0.45)
        font.pixelSize: Theme.fontCaption
        wrapMode: Text.Wrap
    }
}
