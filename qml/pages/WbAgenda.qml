// WbAgenda: the workbench's 日程 section, laid out as 岛仔's calendar page (daozai docs/images/calendar.png) across
// the whole content area: on the left, under the section switch, this month's calendar (Monday first, today on an
// accent disc); a divider; on the right 今天 · 11月1日, the meeting on now or next with its time big, how soon on an
// accent chip and its end, its title with 加入 when it has a link, then the rest of the day as rows (time, title, join).
// 已结束 N shows the meetings that ended. Rows come from the agenda card (agenda_cards.cpp, kind "event").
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
    readonly property var rest: events.filter(r => (!hero || r.id !== hero.id) && (showPast || r.state !== "past"))
    readonly property bool joinable: !!hero && !!hero.action
    readonly property date today: wb.today
    readonly property var grid: Wb.monthGrid(today)
    readonly property int calW: wb.leftW
    readonly property int rightX: calW + wb.gap + 1

    Item { // the month, under the switch: a weekday line and the weeks
        id: cal
        objectName: "wbCalendar"
        y: root.wb.switchH + 4
        width: root.calW
        height: root.height - y
        readonly property real cellW: width / 7
        readonly property real cellH: height / (root.grid.rows + 1)
        Repeater {
            model: ["一", "二", "三", "四", "五", "六", "日"]
            Text {
                required property string modelData
                required property int index
                x: index * cal.cellW
                width: cal.cellW
                height: cal.cellH
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: modelData
                color: root.wb.muted
                font.pixelSize: 10
            }
        }
        Repeater {
            model: root.grid.cells
            Item {
                id: cell
                required property var modelData
                required property int index
                x: (index % 7) * cal.cellW
                y: (Math.floor(index / 7) + 1) * cal.cellH
                width: cal.cellW
                height: cal.cellH
                Rectangle {
                    visible: cell.modelData.today
                    anchors.centerIn: parent
                    width: Math.min(cal.cellH + 2, cal.cellW); height: width; radius: width / 2
                    color: root.wb.accent
                }
                Text {
                    anchors.centerIn: parent
                    text: cell.modelData.n
                    color: cell.modelData.today || cell.modelData.inMonth ? "#ffffff" : "#5a5a5e"
                    font.pixelSize: 11
                    font.weight: cell.modelData.today ? Font.Bold : Font.Normal
                    font.features: { "tnum": 1 }
                }
            }
        }
    }

    Rectangle { // 岛仔's divider between the month and the day
        x: root.calW + root.wb.gap / 2
        y: 4
        width: 1
        height: root.height - 8
        color: Qt.rgba(1, 1, 1, 0.12)
    }

    Item { // the day
        id: day
        x: root.rightX
        width: root.width - x
        height: root.height
        Text {
            id: head
            width: pastTap.visible ? pastTap.x - 8 : parent.width
            text: "今天 · " + Wb.dayLabel(root.today)
            color: root.wb.accent
            font.pixelSize: 12
            font.weight: Font.Bold
            elide: Text.ElideRight
        }
        Text { // 已结束 N: the meetings that ended join the rows
            id: pastTap
            objectName: "wbAgendaPast"
            visible: root.past.length > 0
            anchors.right: parent.right
            anchors.verticalCenter: head.verticalCenter
            text: (root.showPast ? "收起已结束 " : "已结束 ") + root.past.length
            color: pastHover.hovered ? "#ffffff" : root.wb.muted
            font.pixelSize: 11
            HoverHandler { id: pastHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.showPast = !root.showPast }
        }

        Text { // the meeting's time, big
            id: time
            objectName: "wbAgendaTime"
            y: 15
            width: Math.min(implicitWidth, parent.width * 0.45)
            text: root.hero ? root.hero.time : ""
            color: "#ffffff"
            font.pixelSize: 28
            font.weight: Font.Bold
            font.features: { "tnum": 1 }
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 18
            elide: Text.ElideRight
        }
        Text { // its end, beside the time
            visible: text !== ""
            x: time.x + time.width + 5
            width: chip.x - 6 - x
            anchors.baseline: time.baseline
            text: root.hero && root.hero.end && root.hero.state !== "now" ? root.hero.end + " 结束" : ""
            color: root.wb.muted
            font.pixelSize: 11
            elide: Text.ElideRight
        }
        Rectangle { // how soon, on 岛仔's dark accent chip
            id: chip
            objectName: "wbAgendaChip"
            visible: !!root.hero
            anchors.right: parent.right
            anchors.verticalCenter: time.verticalCenter
            width: Math.min(chipText.implicitWidth + 14, parent.width * 0.4)
            height: 20
            radius: 10
            color: Qt.rgba(root.wb.accent.r, root.wb.accent.g, root.wb.accent.b, 0.2)
            Text {
                id: chipText
                anchors.centerIn: parent
                width: parent.width - 12
                horizontalAlignment: Text.AlignHCenter
                text: root.hero ? Agenda.chip(root.hero, root.wb.clock) : ""
                color: root.wb.accent
                font.pixelSize: 11
                font.weight: Font.Bold
                elide: Text.ElideRight
            }
        }

        Text { // the meeting's title (or, with none ahead, what the day holds)
            id: title
            objectName: "wbAgendaTitle"
            y: root.hero ? 50 : 24
            width: Math.min(implicitWidth, (join.visible ? join.x - 8 : parent.width))
            text: root.hero ? root.hero.title || "会议"
                            : root.detail.calendarError || (root.past.length ? "今天的日程都结束了" : "今天还没有安排")
            color: root.hero ? "#ffffff" : root.wb.muted
            font.pixelSize: root.hero ? 15 : 14
            font.weight: root.hero ? Font.Bold : Font.Normal
            elide: Text.ElideRight
            maximumLineCount: 1
        }
        Text { // its place, grey after the title while there is room
            visible: !!root.hero && !!root.hero.sub && width > 24
            x: title.x + title.width + 8
            width: (join.visible ? join.x - 8 : parent.width) - x
            anchors.baseline: title.baseline
            text: root.hero ? root.hero.sub || "" : ""
            color: root.wb.muted
            font.pixelSize: 12
            elide: Text.ElideRight
            maximumLineCount: 1
        }
        WbPill {
            id: join
            visible: root.joinable
            anchors.right: parent.right
            anchors.verticalCenter: title.verticalCenter
            height: 22
            primary: Agenda.joinSoon(root.hero, root.wb.clock)
            accent: root.wb.accent
            iconName: "link"
            text: "加入"
            tip: root.hero ? "加入 " + (root.hero.title || "会议") : ""
            onClicked: root.wb.act(root.card, root.hero.action)
        }
        WbPill {
            visible: !root.hero
            y: title.y + title.height + 10
            height: 24
            iconName: "plus-fill"
            text: "加一个"
            tip: "在待办里用一句话添加, 如 15:00 写周报"
            onClicked: root.wb.show("todo")
        }

        Rectangle {
            id: rule
            visible: !!root.hero && root.rest.length > 0
            y: 73
            width: parent.width
            height: 1
            color: Qt.rgba(1, 1, 1, 0.12)
        }
        ListView { // the rest of the day
            id: list
            objectName: "wbAgendaList"
            visible: !!root.hero || root.showPast
            y: root.hero ? 76 : title.y + title.height + 4
            width: parent.width
            height: parent.height - y
            clip: true
            interactive: contentHeight > height + 0.5
            boundsBehavior: Flickable.StopAtBounds
            model: root.hero ? root.rest : root.showPast ? root.past : []
            delegate: Item {
                id: row
                objectName: "wbAgendaRow"
                required property var modelData
                readonly property bool gone: modelData.state === "past"
                width: ListView.view.width
                height: 17
                Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: -4
                    radius: 6
                    color: hover.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
                }
                HoverHandler { id: hover }
                Text {
                    id: rowTime
                    width: 38
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.time || ""
                    color: row.gone ? "#5a5a5e" : root.wb.muted
                    font.pixelSize: 11
                    font.features: { "tnum": 1 }
                    elide: Text.ElideRight
                }
                Text {
                    x: rowTime.width + 4
                    width: (rowJoin.visible ? rowJoin.x - 6 : row.width) - x
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.title || ""
                    color: row.gone ? "#6e6e73" : "#ffffff"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
                GlyphButton {
                    id: rowJoin
                    visible: !!row.modelData.action && !row.gone
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "link"
                    size: 12
                    color: Agenda.joinSoon(row.modelData, root.wb.clock) ? root.wb.accent : Qt.rgba(1, 1, 1, 0.55)
                    tip: "加入"
                    onClicked: root.wb.act(root.card, row.modelData.action)
                }
            }
        }
    }
}
