// WbAgenda: the workbench's 日程 section, as 岛仔's calendar page folded into one row: on the left the meeting on now
// or next (its time big, how soon in the accent, its place or end), 加入 when it has a link and 已结束 N to show the
// ones that ended; on the right today's meetings, that one first on an accent tint, each with its time and 加入.
// Rows come from the agenda card (agenda_cards.cpp, kind "event").
//   WbAgenda { wb: page; card: agendaCard }
import QtQuick
import HxUi

import "agenda.js" as Agenda
import "workbench.js" as Wb

Item {
    id: root
    objectName: "wbAgenda"
    required property Item wb
    property var card: null
    property bool showPast: false
    readonly property var detail: card && card.detail ? card.detail : ({})
    readonly property var events: Wb.rows(card, "event")
    readonly property var hero: Wb.heroEvent(events)
    readonly property var past: events.filter(r => r.state === "past")
    // the meeting on now or next leads the list (its title in full), then the rest of the day
    readonly property var rest: (hero ? [hero] : []).concat(events.filter(r => (!hero || r.id !== hero.id) && (showPast || r.state !== "past")))
    readonly property bool joinable: !!hero && !!hero.action

    Item { // the left column under the switch
        x: 0
        y: root.wb.switchH + 2
        width: root.wb.leftW
        height: root.height - y
        WbHero {
            width: parent.width
            value: root.hero ? root.hero.time : String(root.events.length)
            caption: root.hero ? Agenda.chip(root.hero, root.wb.clock) : root.events.length ? "已全部结束" : "今天"
            detail: root.hero ? root.hero.sub || (root.hero.end ? "到 " + root.hero.end : root.hero.title || "") : "没有日程"
            hot: !!root.hero
            accent: root.wb.accent
        }
        Row {
            anchors.bottom: parent.bottom
            width: parent.width
            spacing: 8
            WbPill {
                visible: root.joinable
                primary: Agenda.joinSoon(root.hero, root.wb.clock)
                accent: root.wb.accent
                iconName: "link"
                text: "加入"
                tip: root.hero ? "加入 " + (root.hero.title || "会议") : ""
                onClicked: root.wb.act(root.card, root.hero.action)
            }
            WbPill {
                visible: root.past.length > 0
                on: root.showPast
                accent: root.wb.accent
                iconName: root.showPast ? "eye-off" : "clock"
                text: (root.showPast ? "收起 " : "已结束 ") + root.past.length
                onClicked: root.showPast = !root.showPast
            }
            WbPill {
                visible: !root.joinable && root.past.length === 0
                iconName: "plus-fill"
                text: "加一个"
                tip: "在待办里用一句话添加, 如 15:00 写周报"
                onClicked: root.wb.show("todo")
            }
        }
    }

    WbCard {
        x: root.wb.leftW + root.wb.gap
        width: root.width - x
        height: root.height
        rowHeight: 32
        model: root.rest
        empty: root.detail.calendarError || (root.past.length ? "今天的日程都结束了" : "今天还没有安排")
        delegate: Item {
            id: row
            objectName: "wbAgendaRow"
            required property var modelData
            readonly property bool gone: modelData.state === "past"
            readonly property bool lead: !!root.hero && modelData.id === root.hero.id
            width: ListView.view.width - (ListView.view.more ? 6 : 0)
            height: 32
            Rectangle {
                anchors.fill: parent
                radius: 8
                color: row.lead ? Qt.rgba(root.wb.accent.r, root.wb.accent.g, root.wb.accent.b, 0.14)
                     : hover.hovered ? Qt.rgba(1, 1, 1, 0.05) : "transparent"
            }
            HoverHandler { id: hover }
            Text { // the time column: as wide as "00:00", 全天 fits
                id: time
                x: 6
                width: 40
                anchors.verticalCenter: parent.verticalCenter
                text: row.modelData.time || ""
                color: row.lead ? root.wb.accent : row.gone ? "#5a5a5e" : root.wb.muted
                font.pixelSize: 12
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
            Text {
                x: time.x + time.width + 6
                width: (join.visible ? join.x - 6 : row.width - 6) - x
                anchors.verticalCenter: parent.verticalCenter
                text: row.modelData.title || ""
                color: row.gone ? "#6e6e73" : "#ffffff"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            GlyphButton {
                id: join
                visible: !!row.modelData.action && !row.gone
                anchors.right: parent.right
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                iconName: "link"
                size: 15
                color: Agenda.joinSoon(row.modelData, root.wb.clock) ? root.wb.accent : Qt.rgba(1, 1, 1, 0.7)
                tip: "加入"
                onClicked: root.wb.act(root.card, row.modelData.action)
            }
        }
    }
}
