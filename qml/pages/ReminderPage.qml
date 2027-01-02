// ReminderPage: a reminder card (喝水 / 会议 / 下雨 …) inside the island, laid out as 岛仔's notice cards
// (daozai src/extras.rs:866-1000): 16 px in from both sides of the panel, nothing drawn past them (#171).
//  - a meeting (the card says a start time, "会议 15:00"): 岛仔's meeting notice (extras.rs:866-918) — the source
//    tile 36 at (16, 28), the start time 30 px at x 64, the countdown / what-it-is chip right-aligned at 16 from the
//    edge, the title 15 px under the time (one line, elided, never past the chip's right edge), a hairline at y 84,
//    then the footer at y 98 (24 tall): the time / place on the left, the actions as capsules on the right — the
//    left text stops 12 px before the first capsule instead of running into 知道了 / 加入会议.
//  - anything else (the water reminder, which fires every 40 min and so is seen all day; the rain reminder): the
//    tile 36, the title 15 px and what-it-is (每 40 分钟) under it, the body in two lines at most, the hairline and the
//    same footer (今天 · 1月3日 on the left).
// The tile draws the card's own glyph (CardIcon: "heart|bell" → the first drawable) on the source's colour; a
// calendar source is a small calendar page (weekday band + day). Acting collapses every screen.
//   ReminderPage { card: controller.card; onAct: id => controller.act(id) }
import QtQuick
import HxUi
import "island.js" as Island

Item {
    id: root
    objectName: "reminderPage"
    property var card
    property bool busy: false
    readonly property var fallbackActions: [
        { id: "snooze", label: "10 分钟后", style: "plain" },
        { id: "silence", label: "静音", style: "plain" },
        { id: "done", label: "知道了", style: "primary" }
    ]
    signal act(string actionId)

    // 岛仔 geometry (extras.rs meeting notice, 360 wide: content 16 … 344)
    readonly property real pad: 16
    readonly property real textX: 64                  // the time / title column
    readonly property real edge: width - pad
    readonly property color cBTN: "#28282b"           // daozai src/theme.rs:29 BTN
    readonly property color cBTN2: Qt.rgba(32 / 255, 32 / 255, 32 / 255, 1) // extras.rs:906 Color32::from_gray(32)
    readonly property color cJOIN: Qt.rgba(10 / 255, 96 / 255, 214 / 255, 1) // daozai src/calendar_ui.rs:20 JOIN_BLUE
    readonly property color cMUTED: Qt.rgba(174 / 255, 174 / 255, 174 / 255, 1) // extras.rs:867 secondary gray(174)
    readonly property color cGRAY: "#b2b2ba"          // daozai src/theme.rs:27
    readonly property color cRULE: Qt.rgba(36 / 255, 36 / 255, 36 / 255, 1) // extras.rs:882 gray(36)

    readonly property var actions: card && card.actions && card.actions.length ? card.actions : fallbackActions
    readonly property var primary: actions.find(a => a.style === "primary") || actions[0]
    readonly property var others: primary ? actions.filter(a => a.id !== primary.id) : actions
    readonly property string value: (card && card.value) || ""
    readonly property string subtitle: (card && card.subtitle) || ""
    // "会议 15:00" → "15:00": a card that says a start time is a meeting; the rest of the value is its chip
    readonly property string timeText: {
        const m = value.match(/\b\d{1,2}:\d{2}\b/)
        return m ? m[0] : ""
    }
    readonly property bool timed: timeText !== ""
    readonly property string chipText: timed ? value.replace(timeText, "").replace(/\s*·\s*$/, "").replace(/^\s*·\s*/, "").replace(/\s+·/, " ·").trim() : ""
    readonly property date now: new Date()
    readonly property string dateText: "今天 · " + (now.getMonth() + 1) + "月" + now.getDate() + "日"
    // what kind of source the tile stands for (its colour): water / calendar / weather / anything else
    readonly property string source: {
        const id = String((card && card.id) || ""), icon = String((card && card.icon) || "")
        if (/water|drink|喝水/.test(id + " " + value))
            return "water"
        if ((card && card.provider) === "agenda" || icon === "calendar")
            return "calendar"
        if ((card && card.provider) === "weather")
            return "weather"
        return ""
    }

    implicitWidth: Dz.kPW
    implicitHeight: footer.y + footer.height + 14

    // ---- the source tile 36 × 36 (extras.rs:869 notice_icon scaled 36/28 at (34, 46)) ----
    Item {
        id: tile
        objectName: "reminderTile"
        x: root.pad; y: root.timed ? 28 : 16
        width: 36; height: 36
        Rectangle { // the calendar source: a white page with a red weekday band and the day (日程 / 会议)
            visible: root.source === "calendar"
            anchors.fill: parent; radius: 9; color: "#ffffff"; clip: true
            Rectangle { width: parent.width; height: 12; color: "#ff3b30" }
            Text { y: 0; width: parent.width; height: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                   text: "周" + "日一二三四五六"[root.now.getDay()]; color: "#ffffff"; font.pixelSize: 8; font.weight: Font.Bold }
            Text { y: 12; width: parent.width; height: parent.height - 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                   text: root.now.getDate(); color: "#1c1c1e"; font.pixelSize: 16; font.weight: Font.Bold; font.features: { "tnum": 1 } }
        }
        Rectangle { // every other source: its glyph on a tinted tile
            visible: root.source !== "calendar"
            anchors.fill: parent; radius: 10
            color: root.source === "water" ? Qt.rgba(74 / 255, 168 / 255, 255 / 255, 0.18)
                 : root.source === "weather" ? Qt.rgba(96 / 255, 170 / 255, 255 / 255, 0.16) : root.cBTN
            CardIcon {
                anchors.centerIn: parent
                icon: root.source === "water" ? "droplets" : Island.glyph(root.card)
                size: 22; radius: 6
                tint: root.source === "water" ? "#4aa8ff" : root.source === "weather" ? "#60aaff" : "#ffffff"
            }
        }
    }

    // ---- a meeting: the start time, the chip, the title (extras.rs:876-881) ----
    Text { // 14:00
        id: time
        visible: root.timed
        x: root.textX; y: 33 - height / 2
        text: root.timeText
        color: "#ffffff"; font.pixelSize: 30; font.weight: Font.DemiBold; font.features: { "tnum": 1 }
    }
    Rectangle { // 10 分钟后 / 会议 · 产品与设计周会: right-aligned, never over the time
        id: chip
        visible: root.timed && root.chipText !== ""
        readonly property real room: root.edge - (time.x + time.implicitWidth + 12)
        width: Math.max(0, Math.min(chipT.implicitWidth + 16, room)); height: 20; radius: 10
        x: root.edge - width; y: 23
        color: Qt.rgba(28 / 255, 28 / 255, 28 / 255, 1) // extras.rs:879 gray(28)
        Text { id: chipT; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 16)
               text: root.chipText; color: "#ffffff"; font.pixelSize: 11; font.weight: Font.DemiBold; elide: Text.ElideRight }
    }

    // ---- the title: under the time (a meeting) or beside the tile (anything else) ----
    Text {
        objectName: "reminderTitle"
        x: root.textX
        y: root.timed ? 64 - height / 2 : 16
        width: root.edge - x
        text: (root.card && root.card.title) || ""
        color: "#ffffff"; font.pixelSize: root.timed ? 15 : 16; font.weight: Font.DemiBold
        elide: Text.ElideRight; maximumLineCount: 1
    }
    Text { // not a meeting: what it is, under the title (喝水提醒 · 每 40 分钟)
        id: kindLine
        visible: !root.timed && root.value !== ""
        x: root.textX; y: 38
        width: root.edge - x
        text: root.value
        color: root.cGRAY; font.pixelSize: 12; elide: Text.ElideRight; maximumLineCount: 1
    }
    Text { // not a meeting: the body, two lines at most
        id: body
        objectName: "reminderBody"
        visible: !root.timed && root.subtitle !== ""
        x: root.textX; y: 60
        width: root.edge - x
        text: root.subtitle
        color: root.cMUTED; font.pixelSize: 12; lineHeight: 1.15
        wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight
    }

    Rectangle { // hairline (extras.rs:882 seg 16 → 344 at y 84)
        id: rule
        x: root.pad; width: root.edge - x; height: 1
        y: root.timed ? 84 : Math.max(tile.y + tile.height, body.visible ? body.y + body.height : kindLine.y + kindLine.height) + 12
        color: root.cRULE
    }

    // ---- footer (extras.rs:883-918): the time / place or the date on the left, the actions on the right ----
    Item {
        id: footer
        objectName: "reminderFooter"
        x: root.pad; y: rule.y + 13
        width: root.edge - x; height: 24
        Text {
            objectName: "reminderFooterText"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(0, buttons.x - 12)
            // a meeting: its time and place; else the day (the water reminder's body is already above)
            text: root.timed && root.subtitle !== "" ? root.subtitle : root.dateText
            color: root.cMUTED; font.pixelSize: 11; elide: Text.ElideRight; maximumLineCount: 1
        }
        Row {
            id: buttons
            objectName: "reminderActions"
            x: parent.width - width
            spacing: 8
            Repeater {
                model: root.others.concat(root.primary ? [root.primary] : [])
                Rectangle {
                    id: pill
                    required property var modelData
                    readonly property bool main: !!root.primary && modelData.id === root.primary.id
                    readonly property bool join: main && modelData.id === "join"
                    width: Math.max(main ? 64 : 48, label.implicitWidth + 24); height: 24; radius: 12
                    color: join ? (hov.hovered ? Qt.rgba(28 / 255, 112 / 255, 230 / 255, 1) : root.cJOIN)
                         : main ? (hov.hovered ? "#38383c" : Qt.rgba(42 / 255, 42 / 255, 42 / 255, 1))
                         : (hov.hovered ? Qt.rgba(48 / 255, 48 / 255, 48 / 255, 1) : root.cBTN2)
                    opacity: root.busy ? 0.5 : 1
                    Text { id: label; anchors.centerIn: parent; text: pill.modelData.label
                           color: pill.main ? "#ffffff" : "#e6e6ea"; font.pixelSize: 11; font.weight: Font.DemiBold }
                    HoverHandler { id: hov; cursorShape: Qt.PointingHandCursor }
                    TapHandler { enabled: !root.busy; onTapped: root.act(pill.modelData.id) }
                }
            }
        }
    }
}
