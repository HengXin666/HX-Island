// HxAppsPage: 「HX 应用」, the owner's HX apps that are running, in 岛仔's 工作台 slot (daozai src/app.rs:102
// OFFICE_PAGE, first in page_order) and drawn in the 工作台's card language (daozai src/office/tabs.rs:69
// office_card / office_head / office_head_button, src/office/mod.rs:37 PAD / HEAD / ROW). One card per app:
// the head row is the app's own icon (its icon theme name, wiki app-icons), its name and a short status, the app's
// main switch as a capsule on the right (HX-Pxy 系统代理, HX-IDM 全部暂停, HX-Hako 现在备份) and › to open the app;
// under it one row per card the app has on the island: its line on the left, its figure on the right, a thin bar
// for a download / backup in progress. An app that is not running has no card and is not listed.
// 640 wide (a page wider than the 419 panel: the frame's page_width follows pageWidth), the cards two to a row so all
// six apps fit the frame's body without scrolling; a lone app spans the row.
//   HxAppsPage { cards: Island.hxAppRows(allCards); hub: Hub }   (ExpandedView passes hxRows)
pragma ComponentBehavior: Bound
import QtQuick

import "island.js" as Island

Item {
    id: root
    objectName: "hxAppsPage"
    property var card        // the slot's leading card (unused: the page lists every app)
    property var cards: []   // [{ app, cards }] island.js hxAppRows
    property QtObject hub

    // page contract
    readonly property real pageWidth: 640
    readonly property string pageTitle: "HX "
    readonly property string pageTitleAccent: "应用"
    readonly property color pageTitleAccentColor: dzCYAN
    readonly property var headerActions: []

    readonly property real dzPAD: 14             // daozai src/office/mod.rs:37 PAD
    readonly property real dzHEAD: 34            // daozai src/office/mod.rs:38 HEAD
    readonly property real dzROW: 26             // a status line (office ROW 31 is a list row with a checkbox)
    readonly property real dzGAP: 8              // daozai src/office/tabs.rs:5 GAP
    readonly property real dzRADIUS: 14          // daozai src/office/tabs.rs:73
    readonly property real dzMARGIN: 38          // daozai src/app.rs:33 STATUS_BODY_MARGIN: clear of the ‹ › arrows
    readonly property color dzCARD: "#161618"    // daozai src/theme.rs:31 CARD
    readonly property color dzBTN: "#28282b"     // daozai src/theme.rs:29 BTN
    readonly property color dzBTN_HOVER: "#38383c" // daozai src/theme.rs:30 BTN_HOVER
    readonly property color dzON: "#234d41"      // daozai src/office/mod.rs:381 active capsule
    readonly property color dzON_HOVER: "#2c5e50"
    readonly property color dzON_TEXT: "#b5f4dc"
    readonly property color dzWHITE: "#ffffff"
    readonly property color dzGRAY: "#b2b2ba"    // daozai src/theme.rs:27
    readonly property color dzDIM: "#8e8e99"     // daozai src/theme.rs:28
    readonly property color dzTRACK: "#242427"   // daozai src/theme.rs TRACK
    readonly property color dzCYAN: "#66dbff"    // daozai src/theme.rs:20
    readonly property color dzLINK: "#5aa9ff"    // daozai src/theme.rs:18 LINK_SOFT
    readonly property color dzWARN: "#ff7a6e"    // daozai src/office/tabs.rs:42 WARN

    width: pageWidth
    implicitWidth: pageWidth
    implicitHeight: list.height + 10

    // the app's main switch, as the capsule on its head row
    function mainAction(row) {
        const want = { pxy: ["system-proxy", "toggle"], idm: ["pause_all"], hako: ["backup-now", "capture"] }[row.app.key] || []
        for (const c of row.cards)
            for (const a of (c.actions || []))
                if (want.indexOf(a.id) >= 0)
                    return { card: c, action: a }
        return null
    }
    function headStatus(row) {
        const c = row.cards[0]
        if (row.app.key === "pxy")
            return c.subtitle === "未连接" ? "未连接" : ""
        if (row.app.key === "idm") {
            const a = row.cards.find(x => Island.template(x) === "progress")
            return a ? (a.title || "").replace(/^HX-IDM\s*/, "") : ""
        }
        if (row.app.key === "tokei")
            return c.title || ""
        if (row.app.key === "top") {
            const p = c.detail && c.detail.problems !== undefined ? c.detail.problems : -1
            return p > 0 ? "问题 " + p : p === 0 ? "没有问题" : ""
        }
        return ""
    }
    function capsuleText(row, m) {
        if (row.app.key === "pxy")
            return m.card.active ? "已开启" : "已关闭"
        return m.action.label || m.action.id
    }
    // a card's line: what it says on the left, its figure on the right
    function lineOf(app, c) {
        if (app.key === "pxy")
            return { text: c.subtitle || "", figure: c.value || "" }
        if (app.key === "top") {
            const d = c.detail || {}
            return { text: d.memText ? "内存 " + d.memText : (c.subtitle || ""), figure: d.cpu >= 0 ? "CPU " + d.cpu + "%" : (c.value || "") }
        }
        if (app.key === "idm" && Island.template(c) !== "progress")
            return { text: (c.title || "") + (c.subtitle ? " · " + c.subtitle : ""), figure: "" }
        return { text: c.subtitle || c.title || "", figure: c.value || "" }
    }

    // two cards to a row; both cards of a row take the taller one's height (the rows' lines, as the card lays them out)
    readonly property int columns: cards.length > 1 ? 2 : 1
    readonly property real cardW: (pageWidth - 2 * dzMARGIN - (columns - 1) * dzGAP) / columns
    function naturalH(row) {
        let h = dzHEAD + 6
        for (const c of row.cards) {
            const l = lineOf(row.app, c)
            if (l.text === "" && l.figure === "")
                continue
            const bar = c.progress >= 0 && (Island.template(c) === "progress" || row.app.key === "top")
            h += bar ? dzROW + 4 : dzROW
        }
        return h
    }
    function rowH(i) {
        const a = i - i % columns
        let h = 0
        for (let k = a; k < Math.min(cards.length, a + columns); ++k)
            h = Math.max(h, naturalH(cards[k]))
        return h
    }

    Grid {
        id: list
        x: root.dzMARGIN
        y: 4
        width: root.pageWidth - 2 * root.dzMARGIN
        columns: root.columns
        spacing: root.dzGAP

        Text { // nothing running (the page is then normally hidden, PageRegistry)
            visible: root.cards.length === 0
            width: list.width; height: 60
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
            text: "没有在运行的 HX 应用"
            color: root.dzGRAY; font.pointSize: 12.5 * 0.75
        }

        Repeater {
            model: root.cards
            Rectangle { // office_card: fill CARD, radius 14, white α14 0.8 stroke
                id: appCard
                objectName: "hxApp_" + modelData.app.key
                required property var modelData
                required property int index
                readonly property var app: modelData.app
                readonly property var main: root.mainAction(modelData)
                readonly property var lead: modelData.cards[0]
                width: root.cardW
                height: Math.max(root.dzHEAD + rows.height + 6, root.rowH(index))
                radius: root.dzRADIUS
                color: root.dzCARD
                border.width: 0.8
                border.color: Qt.rgba(1, 1, 1, 14 / 255)

                // office_head: icon at PAD + 6, name 13 Semibold at +20, status 11.5 GRAY after it
                CardIcon {
                    x: root.dzPAD + 6 - 9; y: root.dzHEAD / 2 + 1 - 9
                    icon: "app:" + appCard.app.icon + "|" + appCard.app.glyph
                    size: 18
                }
                Text {
                    id: name
                    x: root.dzPAD + 20
                    anchors.verticalCenter: parent.top; anchors.verticalCenterOffset: root.dzHEAD / 2 + 1
                    text: appCard.app.name
                    color: root.dzWHITE; font.pixelSize: 13; font.weight: Font.DemiBold
                }
                Text {
                    x: name.x + name.implicitWidth + 7
                    width: Math.max(0, (capsule.visible ? capsule.x : more.x) - 6 - x)
                    anchors.verticalCenter: name.verticalCenter; anchors.verticalCenterOffset: 0.5
                    text: root.headStatus(appCard.modelData)
                    elide: Text.ElideRight; maximumLineCount: 1
                    color: text === "未连接" || /^问题/.test(text) ? root.dzWARN : root.dzGRAY
                    font.pointSize: 11.5 * 0.75
                }
                Text { // › opens the app (office_more)
                    id: more
                    x: parent.width - root.dzPAD - implicitWidth
                    anchors.verticalCenter: name.verticalCenter
                    visible: !!appCard.lead.openApp
                    text: "›"; font.pixelSize: 15
                    color: moreHover.hovered ? root.dzWHITE : root.dzDIM
                    HoverHandler { id: moreHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { margin: 6; onTapped: if (root.hub) root.hub.openApp(appCard.lead.id) }
                }
                Rectangle { // office_head_button: capsule 21 high at top + 7, 11 Semibold, text + 20 wide
                    id: capsule
                    objectName: "hxAppSwitch"
                    readonly property bool on: appCard.app.key === "pxy" && !!appCard.main && !!appCard.main.card.active
                    visible: !!appCard.main
                    width: capText.implicitWidth + 20; height: 21; radius: 10.5
                    x: (more.visible ? more.x - 8 : parent.width - root.dzPAD) - width
                    y: 7
                    color: on ? (capHover.hovered ? root.dzON_HOVER : root.dzON) : (capHover.hovered ? root.dzBTN_HOVER : root.dzBTN)
                    Text {
                        id: capText
                        anchors.centerIn: parent
                        text: appCard.main ? root.capsuleText(appCard.modelData, appCard.main) : ""
                        color: capsule.on ? root.dzON_TEXT : root.dzWHITE
                        font.pixelSize: 11; font.weight: Font.DemiBold
                    }
                    HoverHandler { id: capHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: if (root.hub && appCard.main) root.hub.activate(appCard.main.card.id, appCard.main.action.id) }
                }

                Column {
                    id: rows
                    x: root.dzPAD; y: root.dzHEAD - 4
                    width: parent.width - 2 * root.dzPAD
                    Repeater {
                        model: appCard.modelData.cards
                        Item {
                            id: line
                            required property var modelData
                            readonly property var l: root.lineOf(appCard.app, modelData)
                            readonly property bool bar: modelData.progress >= 0 && (Island.template(modelData) === "progress" || appCard.app.key === "top")
                            readonly property bool warn: modelData.urgency >= 2
                            width: rows.width
                            height: line.bar ? root.dzROW + 4 : root.dzROW
                            visible: l.text !== "" || l.figure !== ""
                            Text {
                                x: 0; width: parent.width - (fig.implicitWidth > 0 ? fig.implicitWidth + 10 : 0)
                                y: line.bar ? 3 : (root.dzROW - height) / 2
                                text: line.l.text
                                elide: Text.ElideRight; maximumLineCount: 1
                                color: line.warn ? root.dzWARN : root.dzGRAY
                                font.pixelSize: 12
                            }
                            Text {
                                id: fig
                                anchors.right: parent.right
                                y: line.bar ? 3 : (root.dzROW - height) / 2
                                width: Math.min(implicitWidth, parent.width * 0.6)
                                text: line.l.figure
                                elide: Text.ElideLeft; maximumLineCount: 1
                                color: root.dzWHITE
                                font.pixelSize: 12; font.weight: Font.DemiBold; font.features: { "tnum": 1 }
                            }
                            Rectangle { // progress: 3 px track, link-blue fill (office meeting line, mod.rs:376)
                                visible: line.bar
                                y: parent.height - 7; width: parent.width; height: 3; radius: 1.5
                                color: root.dzTRACK
                                Rectangle {
                                    width: parent.width * Math.max(0, Math.min(1, line.modelData.progress)); height: parent.height; radius: 1.5
                                    color: appCard.app.key === "top" && line.modelData.progress > 0.85 ? root.dzWARN : root.dzLINK
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
