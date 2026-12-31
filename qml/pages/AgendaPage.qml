// AgendaPage: today on the island, laid out as 岛仔's daily pages: the header with the todos done ("1/3"), the item
// on now or next as a card (big time, a chip with how soon, the title on up to two lines, time and place, 加入 for a
// meeting with a link), then the rest of the day as rows with a fixed time column, the title, the repeat as a chip
// and a tick or 加入; ended rows fold behind "已结束 N". Under them two tiles: the focus run (ring and countdown,
// start / end) and water (cups of the goal, a bar, when it rings next, +1 and undo). Last the field to add a todo in
// words ("15:00 写周报"). Everything comes from card.detail (agenda_cards.cpp).
//   AgendaPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island
import "agenda.js" as Agenda

ColumnLayout {
    id: root
    objectName: "agendaPage"
    property var card
    property QtObject hub
    property bool showPast: false
    readonly property var detail: card.detail || ({})
    readonly property var all: (detail.items || []).filter(r => r.kind !== "focus") // the focus tile shows the run
    readonly property int heroIndex: {
        const now = all.findIndex(r => r.state === "now")
        return now >= 0 ? now : all.findIndex(r => r.state === "next")
    }
    readonly property var hero: heroIndex >= 0 ? all[heroIndex] : null
    readonly property var past: all.filter(r => r.state === "past")
    readonly property var open: all.filter((r, i) => i !== heroIndex && r.state !== "past")
    readonly property var listed: showPast ? past.concat(open) : open
    readonly property int maxRows: 4
    readonly property var rows: listed.slice(0, maxRows)
    readonly property var run: detail.focus || ({})
    readonly property bool focusing: run.phase === "work" || run.phase === "break"
    readonly property var water: detail.water || ({})
    readonly property color tileColor: Qt.rgba(1, 1, 1, 0.06)
    readonly property color muted: Qt.rgba(1, 1, 1, 0.5)
    // the countdown and the chip read this; it moves only while the page is on screen
    property real clock: Date.now()
    spacing: Theme.space3

    function act(id) { if (root.hub && id) root.hub.activate(root.card.id, id) }

    Timer {
        interval: root.focusing ? 1000 : 30000
        repeat: true
        running: root.visible && (root.focusing || root.hero !== null)
        onTriggered: root.clock = Date.now()
    }
    TextMetrics { id: clockWidth; font.pixelSize: Theme.fontSmall; font.features: { "tnum": 1 }; text: "00:00" }

    PageHeader {
        Layout.fillWidth: true
        icon: Island.glyph(root.card)
        title: root.card.title || "今天"
        subtitle: root.card.subtitle || ""
        ColumnLayout { // todos done today, as 岛仔's "1/3 已完成"
            visible: (root.detail.todosTotal || 0) > 0
            spacing: 0
            Text {
                Layout.alignment: Qt.AlignRight
                textFormat: Text.StyledText
                text: (root.detail.todosDone || 0) + "<font color='#80ffffff'>/" + (root.detail.todosTotal || 0) + "</font>"
                color: root.detail.todosDone > 0 && root.detail.todosDone === root.detail.todosTotal ? Theme.success : "#ffffff"
                font.pixelSize: Theme.fontStat
                font.weight: Font.DemiBold
                font.features: { "tnum": 1 }
            }
            Text {
                Layout.alignment: Qt.AlignRight
                text: "待办完成"
                color: root.muted
                font.pixelSize: Theme.fontCaption
            }
        }
    }

    Text { // nothing today
        Layout.fillWidth: true
        visible: root.all.length === 0
        text: "今天还没有安排"
        color: Qt.rgba(1, 1, 1, 0.45)
        font.pixelSize: Theme.fontBody
        elide: Text.ElideRight
    }

    Rectangle { // what is on now, or next
        id: heroCard
        objectName: "agendaHero"
        visible: root.hero !== null
        Layout.fillWidth: true
        implicitHeight: heroCol.implicitHeight + 2 * Theme.space3
        radius: Theme.radiusLg
        color: root.tileColor
        readonly property var row: root.hero || ({})
        readonly property bool meeting: row.kind === "event"
        ColumnLayout {
            id: heroCol
            x: Theme.space3; y: Theme.space3
            width: parent.width - 2 * Theme.space3
            spacing: 2
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.space2
                Text {
                    text: heroCard.row.time || ""
                    color: "#ffffff"
                    font.pixelSize: Theme.fontStat
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
                Item { Layout.fillWidth: true }
                Rectangle { // how soon: 进行中 · 到 15:00 / 12 分钟后
                    readonly property string label: Agenda.chip(heroCard.row, root.clock)
                    visible: label !== ""
                    Layout.maximumWidth: heroCol.width * 0.6
                    implicitWidth: chipText.implicitWidth + 16
                    implicitHeight: 20
                    radius: 10
                    color: heroCard.row.state === "now" ? Theme.brandSoft : Qt.rgba(1, 1, 1, 0.08)
                    Text {
                        id: chipText
                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, parent.width - 16)
                        text: parent.label
                        color: heroCard.row.state === "now" ? Theme.brand : Qt.rgba(1, 1, 1, 0.75)
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 2
                spacing: 6
                Icon {
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 2
                    name: Agenda.rowGlyph(heroCard.row)
                    size: 15
                    color: heroCard.row.state === "now" ? Theme.brand : "#ffffff"
                }
                Text {
                    objectName: "agendaHeroTitle"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 60
                    text: heroCard.row.title || ""
                    color: "#ffffff"
                    font.pixelSize: Theme.fontLarge
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    lineHeight: 1.1
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.space2
                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 40
                    text: [heroCard.row.end ? heroCard.row.time + " – " + heroCard.row.end : "", heroCard.row.sub || ""]
                          .filter(s => s !== "").join(" · ")
                    color: root.muted
                    font.pixelSize: Theme.fontSmall
                    font.features: { "tnum": 1 }
                    elide: Text.ElideRight
                }
                GlyphButton {
                    visible: heroCard.meeting && !!heroCard.row.action
                    text: "加入"
                    size: Theme.fontSmall
                    filled: Agenda.joinSoon(heroCard.row, root.clock)
                    onClicked: root.act(heroCard.row.action)
                }
                GlyphButton {
                    visible: heroCard.row.kind === "todo"
                    iconName: heroCard.row.done ? "circle-check" : "check"
                    size: 16
                    color: heroCard.row.done ? Theme.brand : Qt.rgba(1, 1, 1, 0.75)
                    tip: heroCard.row.done ? "标为未完成" : "完成"
                    onClicked: root.act(heroCard.row.action)
                }
            }
        }
    }

    ColumnLayout { // the rest of the day
        Layout.fillWidth: true
        visible: root.rows.length > 0
        spacing: 0
        Repeater {
            model: root.rows
            Item {
                id: row
                objectName: "agendaRow"
                required property var modelData
                readonly property bool past: modelData.state === "past"
                readonly property bool done: !!modelData.done
                Layout.fillWidth: true
                implicitHeight: 30
                Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: -6; anchors.rightMargin: -6
                    radius: Theme.radiusSm
                    color: rowHover.hovered ? Qt.rgba(1, 1, 1, 0.05) : "transparent"
                }
                HoverHandler { id: rowHover }
                RowLayout {
                    anchors.fill: parent
                    spacing: Theme.space2
                    Text { // the time column: as wide as "00:00", 全天 fits
                        Layout.preferredWidth: Math.ceil(clockWidth.advanceWidth) + 2
                        text: row.modelData.time || ""
                        color: Qt.rgba(1, 1, 1, row.past ? 0.3 : 0.55)
                        font.pixelSize: Theme.fontSmall
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                    Item { // a todo's tick (tap to tick it off or back on), a meeting's calendar
                        implicitWidth: 18; implicitHeight: 18
                        Icon {
                            visible: row.modelData.kind !== "todo"
                            anchors.centerIn: parent
                            name: Agenda.rowGlyph(row.modelData)
                            size: 13
                            color: Qt.rgba(1, 1, 1, row.past ? 0.3 : 0.6)
                        }
                        GlyphButton {
                            visible: row.modelData.kind === "todo"
                            anchors.centerIn: parent
                            iconName: row.done ? "circle-check" : "square"
                            size: 14
                            color: row.done ? Theme.brand : Qt.rgba(1, 1, 1, row.past ? 0.35 : 0.7)
                            tip: row.done ? "标为未完成" : "完成"
                            onClicked: root.act(row.modelData.action)
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 48
                        text: row.modelData.title || ""
                        color: Qt.rgba(1, 1, 1, row.past || row.done ? 0.4 : 0.92)
                        font.pixelSize: Theme.fontBody
                        font.strikeout: row.done
                        elide: Text.ElideRight
                    }
                    Rectangle { // 每周一三五 / 每天 / a meeting's place
                        visible: (row.modelData.sub || "") !== ""
                        Layout.maximumWidth: Math.max(48, row.width * 0.34)
                        implicitWidth: subText.implicitWidth + 12
                        implicitHeight: 18
                        radius: 9
                        color: Qt.rgba(1, 1, 1, row.past ? 0.04 : 0.08)
                        Text {
                            id: subText
                            anchors.verticalCenter: parent.verticalCenter
                            x: 6
                            width: parent.width - 12
                            text: row.modelData.sub || ""
                            color: Qt.rgba(1, 1, 1, row.past ? 0.35 : 0.62)
                            font.pixelSize: Theme.fontCaption
                            elide: Text.ElideRight
                        }
                    }
                    GlyphButton {
                        visible: row.modelData.kind === "event" && !!row.modelData.action && !row.past
                        text: "加入"
                        size: Theme.fontCaption
                        filled: Agenda.joinSoon(row.modelData, root.clock)
                        onClicked: root.act(row.modelData.action)
                    }
                }
            }
        }
    }

    RowLayout { // +已结束 N on the left, which part of the list is shown on the right
        Layout.fillWidth: true
        Layout.topMargin: -Theme.space2
        visible: root.past.length > 0 || root.listed.length > root.rows.length
        spacing: Theme.space2
        Text {
            visible: root.past.length > 0
            text: (root.showPast ? "− 收起已结束 " : "+ 已结束 ") + root.past.length
            color: pastHover.hovered ? "#ffffff" : Qt.rgba(1, 1, 1, 0.45)
            font.pixelSize: Theme.fontCaption
            HoverHandler { id: pastHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.showPast = !root.showPast }
        }
        Item { Layout.fillWidth: true }
        Text {
            visible: root.listed.length > root.rows.length
            text: "列表 1–" + root.rows.length + " / " + root.listed.length
            color: Qt.rgba(1, 1, 1, 0.4)
            font.pixelSize: Theme.fontCaption
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
            Layout.maximumWidth: root.width * 0.7
        }
    }

    RowLayout { // the focus run and water, side by side
        Layout.fillWidth: true
        spacing: Theme.space2
        Rectangle {
            id: focusTile
            objectName: "agendaFocusTile"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: 58
            radius: Theme.radiusLg
            color: root.tileColor
            readonly property color ink: root.run.phase === "break" ? Theme.success : Theme.brand
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.space3; anchors.rightMargin: Theme.space1
                spacing: Theme.space2
                Item {
                    implicitWidth: 32; implicitHeight: 32
                    ProgressRing {
                        objectName: "agendaFocusRing"
                        anchors.fill: parent
                        size: 32
                        thickness: 3
                        value: root.focusing ? root.run.progress : 0
                        color: focusTile.ink
                        trackColor: Qt.rgba(1, 1, 1, 0.14)
                    }
                    Icon {
                        anchors.centerIn: parent
                        name: "timer"
                        size: 14
                        color: root.focusing ? focusTile.ink : Qt.rgba(1, 1, 1, 0.7)
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 40
                    spacing: 0
                    Text {
                        Layout.fillWidth: true
                        text: root.focusing ? Agenda.mmss(Agenda.leftMs(root.run, root.clock))
                                            : Agenda.mmss((root.run.workMin || 25) * 60000)
                        color: root.focusing ? "#ffffff" : Qt.rgba(1, 1, 1, 0.8)
                        font.pixelSize: Theme.fontLarge
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.focusing ? (root.run.phase === "work" ? "专注中" : "休息中") + " · 到 " + root.run.until
                                            : root.run.rounds > 0 ? "今天专注 " + root.run.rounds + " 轮" : "番茄专注"
                        color: root.muted
                        font.pixelSize: Theme.fontCaption
                        elide: Text.ElideRight
                    }
                }
                GlyphButton {
                    glyph: root.focusing ? "stop-fill" : "play-fill"
                    size: 15
                    tip: root.focusing ? "结束专注" : "开始专注"
                    onClicked: root.act(root.focusing ? "focus-stop" : "focus-start")
                }
            }
        }
        Rectangle {
            id: waterTile
            objectName: "agendaWaterTile"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: 58
            radius: Theme.radiusLg
            color: root.tileColor
            readonly property bool on: !!root.water.enabled
            readonly property real fill: root.water.goal > 0 ? Math.min(1, root.water.count / root.water.goal) : 0
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.space3; anchors.rightMargin: Theme.space1
                spacing: Theme.space1
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 40
                    spacing: 3
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Icon { name: "droplets"; size: 13; color: waterTile.on ? Theme.info : Qt.rgba(1, 1, 1, 0.45) }
                        Text {
                            Layout.fillWidth: true
                            textFormat: Text.StyledText
                            text: waterTile.on
                                  ? (root.water.count || 0) + "<font color='#80ffffff'> / " + (root.water.goal || 0) + " 杯</font>"
                                  : "<font color='#80ffffff'>饮水提醒 关</font>"
                            color: "#ffffff"
                            font.pixelSize: Theme.fontLarge
                            font.weight: Font.DemiBold
                            font.features: { "tnum": 1 }
                            elide: Text.ElideRight
                        }
                    }
                    Rectangle { // the day's cups against the goal
                        Layout.fillWidth: true
                        visible: waterTile.on
                        implicitHeight: 3
                        radius: 1.5
                        color: Qt.rgba(1, 1, 1, 0.12)
                        Rectangle {
                            width: parent.width * waterTile.fill
                            height: parent.height; radius: parent.radius
                            color: Theme.info
                            Behavior on width { enabled: !Theme.reducedMotion; NumberAnimation { duration: Theme.durFast } }
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: !waterTile.on ? "点一下打开"
                              : root.water.count >= root.water.goal ? "今天已达标"
                              : root.water.next ? "下次 " + root.water.next : "每 " + (root.water.intervalMin || 40) + " 分钟"
                        color: root.muted
                        font.pixelSize: Theme.fontCaption
                        font.features: { "tnum": 1 }
                        elide: Text.ElideRight
                    }
                    TapHandler { enabled: !waterTile.on; onTapped: root.act("water-toggle") }
                }
                GlyphButton {
                    visible: waterTile.on && root.water.count > 0
                    iconName: "rotate-ccw"; size: 13
                    color: Qt.rgba(1, 1, 1, 0.55)
                    tip: "撤销上一杯"
                    onClicked: root.act("water-undo")
                }
                GlyphButton {
                    visible: waterTile.on
                    iconName: "plus"; size: 15
                    tip: "喝了一杯"
                    onClicked: root.act("water-drink")
                }
            }
        }
    }

    TextField {
        id: field
        objectName: "agendaField"
        Layout.fillWidth: true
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
        Layout.topMargin: -Theme.space2
        visible: text !== ""
        text: root.detail.error || root.detail.calendarError || ""
        color: root.detail.error ? "#ff8a8a" : Qt.rgba(1, 1, 1, 0.45)
        font.pixelSize: Theme.fontCaption
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }
}
