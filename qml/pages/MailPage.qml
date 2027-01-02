// MailPage: the 通知 page, 岛仔's 邮箱 page layout (daozai src/pages.rs:1603-1882, ref docs/images/readme/mail.webp) over
// desktop notifications. Page coords 419 wide, nothing above y 36 (the top bar draws the title 「通知」 from pageTitle).
// 岛仔 draws text at BASELINES (c.text(x, y)): here every Text sits on its baseline (anchors.baseline), which is what
// keeps the lines apart (#z3: 「全部已读」 over the time, the subject over the code, ‹微信› over the header).
// Left, only while there is a code: the code card (36,36,140,86) r11 — 「验证码」 51, the app right, the code 23 Bold GREEN
// fitted to 120 at 75 (tap copies, hidden after the countdown → 「已隐藏 · 点击查看」), subject 91, 「点击复制」 / time 108.
// Header (baseline 47): 「未读 N」 at the list's left, 「正文已隐藏」 8 DIM centred 307, 「全部已读」 10 BLUE right at 375.
// List: (182 with a code else 36, 54)-(380,122), scrolls; rows 34 high with a code (name 12, preview 27) else 21.5 (one
// line). Bottom (y 123): ‹ app › switch centred 267, 「全部应用」 first (岛仔's 全部邮箱). Tap a row → reading view, height 236.
//   MailPage { card: notifyCard; otpCard: otp; hub: Hub }
pragma ComponentBehavior: Bound
import QtQuick
import HxUi

Item {
    id: root
    property var card
    property var otpCard
    property QtObject hub

    // page contract (ROUTE.md)
    readonly property string pageTitle: "通知"
    readonly property string pageTitleAccent: ""
    readonly property color pageTitleAccentColor: "#ffffff"
    readonly property var headerActions: []

    readonly property real pageW: 419                 // ROUTE.md page width
    readonly property real readH: 236                 // daozai src/app.rs:3372 reading view height
    readonly property color cCard: "#1c1c1e"          // daozai theme CARD
    readonly property color cGray: Qt.rgba(1, 1, 1, 0.55) // daozai theme GRAY
    readonly property color cGreen: "#34c759"         // daozai theme GREEN
    readonly property color cBlue: "#0a84ff"          // daozai theme BLUE
    readonly property color cDot: Qt.rgba(1, 72 / 255, 72 / 255, 1) // daozai src/app.rs unread dot 255,72,72

    width: pageW
    implicitWidth: pageW
    implicitHeight: reading ? readH : 140
    height: implicitHeight

    readonly property color cDim: Qt.rgba(1, 1, 1, 0.35)  // daozai theme DIM

    property var reading: null
    // 0 = 全部应用, i = groups[i - 1] (岛仔's account switch: 全部邮箱 first)
    property int account: 0
    readonly property var groups: card && card.items ? card.items : []
    readonly property var group: account > 0 && groups.length ? groups[Math.min(account, groups.length) - 1] : null
    readonly property var rows: {
        if (group)
            return (group.rows || []).map(r => Object.assign({ app: group.app, name: group.name || group.app }, r))
        let all = []
        for (const g of groups)
            all = all.concat((g.rows || []).map(r => Object.assign({ app: g.app, name: g.name || g.app }, r)))
        return all.sort((a, b) => (b.at || 0) - (a.at || 0))
    }
    readonly property int unread: group ? (group.unread || 0) : Number(card && card.value || 0)
    readonly property bool bodyHidden: !!(card && card.detail && card.detail.bodyHidden)
    readonly property bool hasCode: !!otpCard
    readonly property real listX: hasCode ? 182 : 36      // daozai mail_list_bounds()
    readonly property real rowH: hasCode ? 34 : 21.5

    // OTP countdown (OtpPage behaviour kept)
    readonly property int hideSec: otpCard && otpCard.detail && otpCard.detail.hideSec ? otpCard.detail.hideSec : 0
    property real now: Date.now()
    readonly property int secondsLeft: hideSec > 0 && otpCard && otpCard.updatedAt
                                       ? Math.max(0, Math.ceil(hideSec - (now - otpCard.updatedAt) / 1000)) : 0
    property bool revealed: false
    property bool copied: false
    readonly property bool codeHidden: hideSec > 0 && secondsLeft === 0 && !revealed
    Timer { interval: 1000; repeat: true; running: root.visible && root.secondsLeft > 0; onTriggered: root.now = Date.now() }

    function hm(at) {
        if (!at) return ""
        const d = new Date(at)
        return String(d.getHours()).padStart(2, "0") + ":" + String(d.getMinutes()).padStart(2, "0")
    }

    // ── empty: 「还没有通知」 13 Bold (42,60) + hint 10.5 (77) ─────────────────────────
    Item {
        visible: !root.otpCard && root.groups.length === 0
        anchors.fill: parent
        Text { x: 42; anchors.baseline: parent.top; anchors.baselineOffset: 60; text: "还没有通知"; color: "#ffffff"; font.pixelSize: 13; font.bold: true }
        Text { x: 42; anchors.baseline: parent.top; anchors.baselineOffset: 77; text: "收到的通知和验证码会出现在这里"; color: root.cGray; font.pointSize: 10.5 * 0.75 }
    }

    // ── code card (36,36,140,86) r11, only while there is a code ───────────────────────────
    Rectangle {
        id: codeCard
        objectName: "otpCard"
        visible: !root.reading && root.hasCode
        x: 36; y: 36; width: 140; height: 86; radius: 11
        color: root.cCard
        Text {
            x: 10; anchors.baseline: parent.top; anchors.baselineOffset: 51 - 36
            text: "验证码"; color: root.cGray; font.pointSize: 10.5 * 0.75
        }
        Text {
            x: 52; width: 78; anchors.baseline: parent.top; anchors.baselineOffset: 51 - 36; horizontalAlignment: Text.AlignRight
            text: root.otpCard ? (root.otpCard.title || "") : ""; elide: Text.ElideRight
            color: "#ffffff"; font.pointSize: 10.5 * 0.75; font.weight: Font.DemiBold
        }
        Text {
            objectName: "otpCode"
            x: 10; width: 120; anchors.baseline: parent.top; anchors.baselineOffset: 75 - 36
            text: !root.otpCard ? "" : root.codeHidden ? "••••••" : (root.otpCard.value || "")
            color: root.cGreen
            font.pixelSize: 23; font.bold: true; font.features: { "tnum": 1 }
            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 10
        }
        Text {
            x: 10; width: 120; anchors.baseline: parent.top; anchors.baselineOffset: 91 - 36
            text: root.otpCard ? (root.otpCard.subtitle || "") : ""; elide: Text.ElideRight
            color: Qt.rgba(190 / 255, 190 / 255, 190 / 255, 1); font.pointSize: 10.5 * 0.75
        }
        Text {
            x: 10; width: 86; anchors.baseline: parent.top; anchors.baselineOffset: 108 - 36; elide: Text.ElideRight
            text: root.copied ? "已复制" : root.codeHidden ? "已隐藏 · 点击查看"
                  : root.secondsLeft > 0 ? "点击复制 · " + root.secondsLeft + "s" : "点击复制"
            color: root.cDim; font.pointSize: 10.5 * 0.75; font.features: { "tnum": 1 }
        }
        Text {
            x: 130 - implicitWidth; anchors.baseline: parent.top; anchors.baselineOffset: 108 - 36
            text: root.otpCard ? root.hm(root.otpCard.updatedAt) : ""
            color: root.cGray; font.pixelSize: 10; font.features: { "tnum": 1 }
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler {
            enabled: !!root.otpCard
            onTapped: {
                if (root.codeHidden) { root.revealed = true; return }
                root.hub.activate(root.otpCard.id, "copy"); root.copied = true; copiedReset.restart()
            }
        }
        Timer { id: copiedReset; interval: 1500; onTriggered: root.copied = false }
    }

    // ── header (y 33..52, baseline 47), list (listX,54)-(380,122), app switch (y 123) ──────────
    Item {
        id: listPart
        visible: !root.reading && root.groups.length > 0
        anchors.fill: parent
        Text {
            objectName: "unreadLabel"
            x: root.listX + 6; anchors.baseline: parent.top; anchors.baselineOffset: 47
            text: "未读 " + root.unread; color: "#ffffff"; font.pixelSize: 10; font.weight: Font.DemiBold
        }
        Text {
            visible: root.bodyHidden
            x: 307 - implicitWidth / 2; anchors.baseline: parent.top; anchors.baselineOffset: 46
            text: "正文已隐藏"; color: root.cDim; font.pixelSize: 8
        }
        Text {
            objectName: "readAll"
            x: 375 - implicitWidth; anchors.baseline: parent.top; anchors.baselineOffset: 47
            text: "全部已读"; color: root.cBlue; font.pixelSize: 10
            TapHandler { onTapped: root.hub.activate(root.card.id, "clear") }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
        ListView {
            id: list
            objectName: "notifyList"
            x: root.listX; y: 54; width: 380 - root.listX; height: 122 - 54
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.rows
            delegate: Item {
                id: row
                required property var modelData
                readonly property real rowW: list.width - 12 // daozai row_w = bounds width - 12 (room for the bar)
                width: list.width; height: root.rowH
                readonly property string second: modelData.body || (root.group ? "" : (modelData.name || ""))
                Rectangle { visible: rowHover.hovered; x: 0; y: 0; width: row.rowW; height: root.rowH - 1; radius: 5; color: Qt.rgba(29 / 255, 29 / 255, 29 / 255, 1) }
                Rectangle { x: 5 - 2.1; y: (root.hasCode ? 8 : 10.5) - 2.1; width: 4.2; height: 4.2; radius: 2.1; color: root.cDot }
                Text { // time, right (row_w - 6, cy + 4)
                    id: time
                    x: row.rowW - 6 - implicitWidth; anchors.baseline: parent.top; anchors.baselineOffset: root.hasCode ? 12 : 14
                    text: root.hm(row.modelData.at); color: root.cGray; font.pixelSize: 10; font.features: { "tnum": 1 }
                }
                Text { // the sender / title, Semibold
                    id: who
                    x: 12; anchors.baseline: parent.top; anchors.baselineOffset: root.hasCode ? 12 : 14
                    width: root.hasCode ? time.x - 6 - x : Math.min(implicitWidth, row.second ? 110 : time.x - 6 - x)
                    text: row.modelData.summary || ""; elide: Text.ElideRight
                    color: "#ffffff"; font.pixelSize: 11; font.weight: Font.DemiBold
                }
                Text { // preview: under the name with a code, after it on the one line without
                    visible: text !== "" && width > 10
                    x: root.hasCode ? 12 : who.x + who.width + 6
                    anchors.baseline: parent.top; anchors.baselineOffset: root.hasCode ? 27 : 14
                    width: root.hasCode ? row.rowW - 20 : time.x - 8 - x
                    text: row.second; elide: Text.ElideRight
                    color: root.hasCode ? root.cGray : Qt.rgba(210 / 255, 210 / 255, 210 / 255, 1)
                    font.pointSize: (root.hasCode ? 10 : 10.5) * 0.75
                }
                Rectangle { x: 6; y: root.rowH - 0.5; width: row.rowW - 12; height: 0.5; color: Qt.rgba(40 / 255, 40 / 255, 40 / 255, 1) }
                HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.reading = row.modelData }
            }
        }
        // ‹ app › (daozai: ‹ at 176+8, › at 339+8, 12 Bold BLUE; the name 9 centred 267, fitted to 144)
        Item {
            objectName: "appSwitch"
            x: 176; y: 123; width: 339 + 16 - 176; height: 16
            visible: root.groups.length > 1
            Text { x: 8 - implicitWidth / 2; anchors.baseline: parent.top; anchors.baselineOffset: 12; text: "‹"; color: root.cBlue; font.pixelSize: 12; font.bold: true }
            Text { x: 339 - 176 + 8 - implicitWidth / 2; anchors.baseline: parent.top; anchors.baselineOffset: 12; text: "›"; color: root.cBlue; font.pixelSize: 12; font.bold: true }
            Text {
                x: 267 - 176 - 72; width: 144; horizontalAlignment: Text.AlignHCenter
                anchors.baseline: parent.top; anchors.baselineOffset: 12
                text: root.group ? (root.group.name || root.group.app || "") : "全部应用"
                color: "#ffffff"; font.pixelSize: 9; elide: Text.ElideMiddle
            }
            TapHandler {
                onTapped: ev => {
                    const n = root.groups.length + 1
                    root.account = ev.position.x < parent.width / 2 ? (root.account + n - 1) % n : (root.account + 1) % n
                }
            }
        }
    }

    // ── reading view, height 236: one card (36,36)-(383,222) r11 as ref mail.webp ─────────────
    Rectangle {
        visible: !!root.reading
        x: 36; y: 36; width: 347; height: root.readH - 36 - 14; radius: 11; color: root.cCard
        Text { x: 14; y: 6; text: root.reading ? (root.reading.name || "") : ""; color: "#ffffff"; font.pixelSize: 12 }
        Text {
            x: parent.width - 14 - implicitWidth; y: 6; text: "返回"; color: root.cGray; font.pixelSize: 11
            TapHandler { onTapped: root.reading = null }
        }
        Text {
            x: parent.width - 70 - implicitWidth; y: 6; text: "阅读全文"; color: root.cGray; font.pixelSize: 11
            TapHandler { onTapped: root.hub.activate(root.card.id, "open:" + (root.reading ? root.reading.app : "")) }
        }
        Text {
            x: 14; width: parent.width - 28; y: 26
            text: root.reading ? (root.reading.summary || "") : ""; elide: Text.ElideRight
            color: "#ffffff"; font.pixelSize: 14; font.bold: true
        }
        Text { x: 14; y: 50; text: root.reading ? (root.reading.name || "") : ""; color: root.cGray; font.pixelSize: 10 }
        Text { x: parent.width - 14 - implicitWidth; y: 50; text: root.reading ? root.hm(root.reading.at) : ""; color: root.cGray; font.pixelSize: 10 }
        Flickable {
            x: 14; y: 70; width: parent.width - 28; height: parent.height - 70 - 34
            clip: true; contentHeight: bodyText.implicitHeight
            Text {
                id: bodyText; width: parent.width
                text: root.reading ? (root.reading.body || "正文已隐藏") : ""
                color: Qt.rgba(1, 1, 1, 0.85); font.pointSize: 11.5 * 0.75; wrapMode: Text.Wrap; lineHeight: 1.4
            }
        }
        Rectangle { x: 14; y: parent.height - 30; width: parent.width - 28; height: 1; color: Qt.rgba(1, 1, 1, 0.08) }
        Text {
            x: 14; y: parent.height - 24
            text: root.codeHidden ? "验证码已隐藏（不代表失效）" : "验证码已显示"
            color: root.cGray; font.pointSize: 10.5 * 0.75
        }
        Text {
            visible: root.secondsLeft > 0 || root.codeHidden
            x: parent.width - 14 - implicitWidth; y: parent.height - 24
            text: root.codeHidden ? "查看 " + root.hideSec + " 秒" : root.secondsLeft + " 秒后隐藏"
            color: root.cBlue; font.pointSize: 10.5 * 0.75
            TapHandler { onTapped: { root.revealed = true } }
        }
    }
}
