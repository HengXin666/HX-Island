// AgendaPage: 岛仔's 日程 page 1:1 (daozai src/calendar_ui.rs page_calendar). Left column: the selected day
// (星期一 above, 11月2日 big), the month with ‹ › and a 7-column grid with today in a blue disc and dots under the
// days that have items. A thin divider. Right column: "今天 · 11月2日" heading, "+ 已结束 N", the featured item
// (time at 23, a chip with how soon, the title at 14 with its source glyph, "15:15 结束"), a separator, then up to
// DAY_ROWS rows (time column, glyph, title, a tick / 加入). Coordinates are 岛仔's card units scaled to our width.
//   AgendaPage { card: activity; hub: Hub }
import QtQuick
import HxUi

import "island.js" as Island
import "agenda.js" as Agenda

Item {
    id: root
    objectName: "agendaPage"
    property var card
    property QtObject hub
    // page contract (ROUTE.md): the top bar draws the title and the header buttons
    readonly property string pageTitle: ""
    readonly property string pageTitleAccent: ""
    readonly property color pageTitleAccentColor: "transparent"
    readonly property var headerActions: [{ id: "today", label: "日程", pill: true }, { id: "add", label: "＋ 新增", pill: true }]
    property bool showPast: false

    // daozai constants
    readonly property int dAY_ROWS: 4                          // daozai src/calendar_ui.rs:12 DAY_ROWS
    readonly property real rOW_H: 18.8                         // daozai src/calendar_ui.rs:13 ROW_H
    readonly property color accent: Qt.rgba(82/255, 162/255, 1, 1) // daozai src/calendar_ui.rs:395
    readonly property color muted: Qt.rgba(142/255, 142/255, 150/255, 1) // daozai src/calendar_ui.rs:396
    readonly property color gray: Qt.rgba(1, 1, 1, 0.62)       // theme::GRAY
    readonly property color chipBg: Qt.rgba(28/255, 48/255, 68/255, 1) // daozai src/calendar_ui.rs:550
    readonly property color btnBg: Qt.rgba(30/255, 30/255, 33/255, 1)  // daozai src/calendar_ui.rs:400
    // 岛仔 lays the page out on a card from x≈28 to x≈384 and y≈36 to y≈206
    readonly property real ox: 0
    readonly property real oy: 0
    readonly property real u: width / 419
    function dx(v) { return (v - ox) * u }
    function dy(v) { return (v - oy) * u }
    function fs(v) { return v * u }

    readonly property var detail: (card && card.detail) || ({})
    readonly property var all: (detail.items || []).filter(r => r.kind !== "focus")
    readonly property int heroIndex: {
        const now = all.findIndex(r => r.state === "now")
        return now >= 0 ? now : all.findIndex(r => r.state === "next")
    }
    readonly property var hero: heroIndex >= 0 ? all[heroIndex] : null
    readonly property var past: all.filter(r => r.state === "past")
    readonly property var open: all.filter((r, i) => i !== heroIndex && r.state !== "past")
    readonly property var listed: showPast ? past.concat(open) : open
    readonly property var rows: listed.slice(0, dAY_ROWS)
    property real clock: Date.now()
    readonly property date today: new Date(clock)
    property int monthShift: 0
    readonly property date month: new Date(today.getFullYear(), today.getMonth() + monthShift, 1)

    implicitWidth: 419
    implicitHeight: 216 * u

    function act(id) { if (root.hub && id) root.hub.activate(root.card.id, id) }

    Timer { interval: 30000; repeat: true; running: root.visible; onTriggered: root.clock = Date.now() }

    // ---- left column: the day and the month -------------------------------------------------------------
    Text { // weekday, accent, 8pt (calendar_ui.rs:442)
        x: root.dx(34); y: root.dy(65) - root.fs(13) - baselineOffset
        text: ["星期日","星期一","星期二","星期三","星期四","星期五","星期六"][root.today.getDay()]
        color: root.accent
        font.pixelSize: root.fs(8)
    }
    Text { // 11月2日, 13pt semibold (calendar_ui.rs:441)
        x: root.dx(34); y: root.dy(65) - baselineOffset
        text: (root.today.getMonth() + 1) + "月" + root.today.getDate() + "日"
        color: "#ffffff"
        font.pixelSize: root.fs(13)
        font.weight: Font.DemiBold
    }
    Repeater { // ‹ 2026年11月 › (calendar_ui.rs:451-453)
        model: [{ x: 45, t: "‹", s: 14, c: "m" }, { x: 87, t: "", s: 9.5, c: "g" }, { x: 129, t: "›", s: 14, c: "m" }]
        Text {
            required property var modelData
            required property int index
            x: root.dx(modelData.x) - width / 2; y: root.dy(84) - height / 2
            text: modelData.t !== "" ? modelData.t : root.month.getFullYear() + "年" + (root.month.getMonth() + 1) + "月"
            color: modelData.c === "m" ? root.muted : root.gray
            font.pixelSize: root.fs(modelData.s)
            TapHandler { enabled: index !== 1; onTapped: root.monthShift += index === 0 ? -1 : 1 }
        }
    }
    Repeater { // 一 二 … 日, 9pt muted (calendar_ui.rs:463)
        model: ["一","二","三","四","五","六","日"]
        Text {
            required property var modelData
            required property int index
            x: root.dx(43 + index * 17.2) - width / 2; y: root.dy(100) - height / 2
            text: modelData; color: root.muted; font.pixelSize: root.fs(9)
        }
    }
    Repeater { // the 6 x 7 grid, 10.2pt (calendar_ui.rs:475-482)
        model: 42
        Item {
            required property int index
            readonly property int lead: (new Date(root.month.getFullYear(), root.month.getMonth(), 1).getDay() + 6) % 7
            readonly property date d: new Date(root.month.getFullYear(), root.month.getMonth(), 1 + index - lead)
            readonly property bool inMonth: d.getMonth() === root.month.getMonth()
            readonly property bool isToday: d.toDateString() === root.today.toDateString()
            readonly property bool hasItems: isToday && root.all.length > 0
            x: root.dx(43 + (index % 7) * 17.2); y: root.dy(116 + Math.floor(index / 7) * 15.6)
            Rectangle {
                visible: parent.isToday
                width: root.u * 12.4; height: width; radius: width / 2
                x: -width / 2; y: -height / 2
                color: root.accent
            }
            Text {
                anchors.centerIn: parent
                text: parent.d.getDate()
                color: parent.isToday ? "#ffffff" : parent.inMonth ? "#ffffff" : Qt.rgba(1, 1, 1, 0.32)
                font.pixelSize: root.fs(10.2)
                font.features: { "tnum": 1 }
            }
            Rectangle {
                visible: parent.hasItems
                width: root.u * 1.8; height: width; radius: width / 2
                x: -width / 2; y: root.u * 8.6 - height / 2
                color: root.accent
            }
        }
    }
    Rectangle { // divider between the columns
        x: root.dx(155); y: root.dy(40); width: 1; height: root.dy(206) - root.dy(40)
        color: Qt.rgba(1, 1, 1, 0.12)
    }

    // ---- right column: the day's items --------------------------------------------------------------------
    Text { // 今天 · 11月2日, 8.8pt semibold accent (calendar_ui.rs:488)
        x: root.dx(167); y: root.dy(44) - baselineOffset
        text: "今天 · " + (root.today.getMonth() + 1) + "月" + root.today.getDate() + "日"
        color: root.accent; font.pixelSize: root.fs(8.8); font.weight: Font.DemiBold
    }
    Text { // + 已结束 N (calendar_ui.rs:530)
        visible: root.past.length > 0
        x: root.dx(248); y: root.dy(44) - height / 2
        text: (root.showPast ? "- 已结束 " : "+ 已结束 ") + root.past.length
        color: root.muted; font.pixelSize: root.fs(8)
        TapHandler { onTapped: root.showPast = !root.showPast }
    }
    Text { // empty state (calendar_ui.rs:515)
        visible: root.all.length === 0
        x: root.dx(271) - width / 2; y: root.dy(76) - height / 2
        text: "今天没有日程"; color: root.gray; font.pixelSize: root.fs(11)
    }
    Rectangle { // ＋ 添加日程 (calendar_ui.rs:518): the next step on Linux is a calendar source (ICS / CalDAV), #174
        objectName: "agendaConnect"
        visible: root.all.length === 0
        x: root.dx(222); y: root.dy(94); width: root.u * 54; height: root.u * 18; radius: root.u * 8
        color: root.btnBg
        Text { anchors.centerIn: parent; text: "＋ 连接日历"; color: "#ffffff"; font.pixelSize: root.fs(9) }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: if (root.hub) root.hub.activate("agenda/today", "settings:calendar") }
    }

    Item { // featured: y 52..120 (calendar_ui.rs:539)
        id: heroItem
        objectName: "agendaHero"
        visible: root.hero !== null
        readonly property var row: root.hero || ({})
        anchors.fill: parent
        Text { // 14:30, 23pt semibold
            x: root.dx(167); y: root.dy(68) - height / 2
            text: heroItem.row.time || ""
            color: "#ffffff"; font.pixelSize: root.fs(23); font.weight: Font.DemiBold; font.features: { "tnum": 1 }
        }
        Rectangle { // 15 分钟后 chip, 14 high radius 7, right at 366
            readonly property string label: Agenda.chip(heroItem.row, root.clock)
            visible: label !== ""
            width: Math.max(root.u * 46, chip.implicitWidth + root.u * 14); height: root.u * 14; radius: height / 2
            x: root.dx(366) - width; y: root.dy(60)
            color: root.chipBg
            Text { id: chip; anchors.centerIn: parent; text: parent.label; color: root.accent
                font.pixelSize: root.fs(7.5); font.weight: Font.DemiBold }
        }
        Rectangle { // source glyph, 16
            x: root.dx(168); y: root.dy(93) - height / 2
            width: root.u * 16; height: width; radius: root.u * 4; color: "#ffffff"
            Icon { anchors.centerIn: parent; name: Agenda.rowGlyph(heroItem.row); size: root.u * 11; color: root.accent }
        }
        Text { // 产品方案评审, 14pt semibold
            objectName: "agendaHeroTitle"
            x: root.dx(189); y: root.dy(93) - height / 2
            width: root.dx(376) - x
            text: heroItem.row.title || ""
            color: "#ffffff"; font.pixelSize: root.fs(14); font.weight: Font.DemiBold; elide: Text.ElideRight
        }
        Text { // 15:15 结束, 8.4pt muted
            x: root.dx(168); y: root.dy(110) - height / 2
            width: root.dx(330) - x
            text: heroItem.row.state === "now" ? (heroItem.row.end ? heroItem.row.end + " 结束" : "进行中")
                                               : (heroItem.row.end ? heroItem.row.end + " 结束" : (heroItem.row.sub || ""))
            color: root.muted; font.pixelSize: root.fs(8.4); elide: Text.ElideRight
        }
        Rectangle { // 加入 (JOIN_BLUE)
            visible: heroItem.row.kind === "event" && !!heroItem.row.action
            x: root.dx(376) - width; y: root.dy(110) - height / 2
            width: joinT.implicitWidth + root.u * 16; height: root.u * 16; radius: root.u * 8
            color: Qt.rgba(10/255, 96/255, 214/255, 1) // daozai src/calendar_ui.rs:20 JOIN_BLUE
            Text { id: joinT; anchors.centerIn: parent; text: "加入"; color: "#ffffff"; font.pixelSize: root.fs(8.4); font.weight: Font.DemiBold }
            TapHandler { onTapped: root.act(heroItem.row.action) }
        }
        Rectangle { // separator under the featured item
            x: root.dx(167); y: root.dy(122); width: root.dx(376) - x; height: 1
            color: Qt.rgba(1, 1, 1, 0.12)
        }
    }

    Repeater { // rows at 130 + i * ROW_H (calendar_ui.rs:539)
        model: root.rows
        Item {
            id: row
            objectName: "agendaRow"
            required property var modelData
            required property int index
            readonly property real cy: root.dy((root.hero ? 130 : 56) + index * root.rOW_H + 8)
            readonly property bool past: modelData.state === "past"
            Text { // 15:30, 8.7pt muted
                x: root.dx(169); y: row.cy - height / 2
                text: row.modelData.time || ""
                color: root.muted; font.pixelSize: root.fs(8.7); font.features: { "tnum": 1 }
            }
            Rectangle { // source glyph, 13
                x: root.dx(204); y: row.cy - height / 2
                width: root.u * 13; height: width; radius: root.u * 3
                color: row.modelData.kind === "todo" ? Qt.rgba(124/255, 92/255, 230/255, 1) : "#ffffff"
                Icon { anchors.centerIn: parent; name: Agenda.rowGlyph(row.modelData); size: root.u * 9
                    color: row.modelData.kind === "todo" ? "#ffffff" : root.accent }
            }
            Text { // title, 10.2pt semibold
                x: root.dx(221); y: row.cy - height / 2
                width: root.dx(352) - x
                text: row.modelData.title || ""
                color: row.past || row.modelData.done ? root.muted : "#ffffff"
                font.pixelSize: root.fs(10.2); font.weight: Font.DemiBold; elide: Text.ElideRight
            }
            Text { // × / ✓ at 366
                visible: !!row.modelData.action
                x: root.dx(366) - width / 2; y: row.cy - height / 2
                text: row.modelData.kind === "todo" ? (row.modelData.done ? "✓" : "○") : "×"
                color: row.modelData.done ? root.accent : root.muted
                font.pixelSize: root.fs(10)
                TapHandler { onTapped: root.act(row.modelData.action) }
            }
        }
    }
    Row { // page dots under the list (ref/calendar.png)
        visible: root.listed.length > root.rows.length
        anchors.horizontalCenter: undefined
        x: root.dx(271) - width / 2; y: root.dy(202)
        spacing: root.u * 3
        Repeater {
            model: Math.min(8, Math.ceil(root.listed.length / root.dAY_ROWS))
            Rectangle {
                required property int index
                width: index === 0 ? root.u * 14 : root.u * 3; height: root.u * 3; radius: height / 2
                color: index === 0 ? "#ffffff" : Qt.rgba(1, 1, 1, 0.3)
            }
        }
    }
}
