// MailPage: 岛仔's 邮箱 page (daozai src/pages.rs:1607-1882, ref docs/images/readme/mail.webp). Page coords 419 wide,
// nothing above y 36 (the top bar draws the title 「邮箱」 from pageTitle). Left: the code card (36,36,140,86) r11 with
// 「验证码」, the sender right, the code big Bold GREEN (tap copies, hidden after the hide countdown → 「已隐藏 · 点击查看」),
// subject, 「点击复制」 and the time. Right: account switch row, 「全部已读」, unread rows (dot, sender Semibold, time, one
// line preview GRAY). Our data: otpCard = the OTP card (value/title/subtitle/detail.hideSec/updatedAt), card = the notify
// card (items = per-app groups with rows). A row opens its app (Hub "open:<app>"). Tap a row → reading view, height 236.
//   MailPage { card: notifyCard; otpCard: otp; hub: Hub }
import QtQuick
import HxUi

Item {
    id: root
    property var card
    property var otpCard
    property QtObject hub

    // page contract (ROUTE.md)
    readonly property string pageTitle: "邮箱"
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

    property var reading: null
    property int account: 0
    readonly property var groups: card && card.items ? card.items : []
    readonly property var group: groups.length ? groups[Math.min(account, groups.length - 1)] : null
    readonly property var rows: group ? (group.rows || []) : []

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

    // ── empty: 「还没有邮箱」 13 Bold (42,60) + hint 10.5 ───────────────────────────
    Column {
        visible: !root.otpCard && root.groups.length === 0
        x: 42; y: 60 - 13
        spacing: 4
        Text { text: "还没有邮箱"; color: "#ffffff"; font.pixelSize: 13; font.bold: true }
        Text { text: "收到的邮件和验证码会出现在这里"; color: root.cGray; font.pointSize: 10.5 * 0.75 }
    }

    // ── code card (36,36,140,86) r11 ───────────────────────────────────────────
    Rectangle {
        id: codeCard
        objectName: "otpCard"
        visible: !root.reading && (root.otpCard || root.groups.length > 0)
        x: 36; y: 36; width: 140; height: 86; radius: 11
        color: root.cCard
        Text { x: 10; y: 51 - 36 - 10; text: "验证码"; color: root.cGray; font.pointSize: 10.5 * 0.75 }
        Text {
            x: 70; width: 60; y: 51 - 36 - 10; horizontalAlignment: Text.AlignRight
            text: root.otpCard ? (root.otpCard.title || "") : ""; elide: Text.ElideRight
            color: root.cGray; font.pointSize: 10.5 * 0.75
        }
        Text {
            objectName: "otpCode"
            x: 10; width: 120; y: 75 - 36 - 20
            text: !root.otpCard ? "------" : root.codeHidden ? "••••••" : (root.otpCard.value || "")
            color: root.otpCard ? root.cGreen : root.cGray
            font.pixelSize: 26; font.bold: true; font.features: { "tnum": 1 }
            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 12
        }
        Text {
            x: 10; width: 120; y: 91 - 36 - 10
            text: root.otpCard ? (root.otpCard.subtitle || "") : "暂无验证码"; elide: Text.ElideRight
            color: Qt.rgba(190 / 255, 190 / 255, 190 / 255, 1); font.pointSize: 10.5 * 0.75
        }
        Text {
            x: 10; y: 108 - 36 - 10
            text: root.copied ? "已复制" : root.codeHidden ? "已隐藏 · 点击查看"
                  : root.secondsLeft > 0 ? "点击复制 · " + root.secondsLeft + "s" : "点击复制"
            color: root.cGray; font.pointSize: 10.5 * 0.75; font.features: { "tnum": 1 }
        }
        Text {
            x: 70; width: 60; y: 108 - 36 - 10; horizontalAlignment: Text.AlignRight
            text: root.otpCard ? root.hm(root.otpCard.updatedAt) : ""
            color: root.cGray; font.pointSize: 10.5 * 0.75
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

    // ── right: account switch (193..338, label centred 267) 9 + 「全部已读」 (375,47) 10 BLUE ─────
    Item {
        visible: !root.reading && root.groups.length > 0
        anchors.fill: parent
        Text {
            x: 193; width: 145; y: 47 - 9
            horizontalAlignment: Text.AlignHCenter
            text: (root.groups.length > 1 ? "‹  " : "") + (root.group ? (root.group.name || root.group.app || "") : "")
                  + (root.groups.length > 1 ? "  ›" : "")
            color: root.cGray; font.pixelSize: 9; elide: Text.ElideMiddle
            TapHandler { onTapped: root.account = (root.account + 1) % Math.max(1, root.groups.length) }
        }
        Text {
            x: 375 - implicitWidth; y: 47 - 10
            text: "全部已读"; color: root.cBlue; font.pixelSize: 10
            TapHandler { onTapped: root.hub.activate(root.card.id, "clear") }
        }
        Column {
            x: 186; y: 40; width: 375 - 186
            Repeater {
                model: root.rows.slice(0, 3)
                Item {
                    required property var modelData
                    width: parent.width; height: 26
                    Rectangle { x: 2; y: 7; width: 5; height: 5; radius: 2.5; color: root.cDot }
                    Text {
                        x: 12; width: parent.width - 56; y: 2
                        text: modelData.summary || ""; elide: Text.ElideRight
                        color: "#ffffff"; font.pixelSize: 11; font.weight: Font.DemiBold
                    }
                    Text {
                        x: parent.width - implicitWidth; y: 3
                        text: root.hm(modelData.at); color: root.cGray; font.pointSize: 9.5 * 0.75
                    }
                    Text {
                        x: 12; width: parent.width - 12; y: 13
                        text: modelData.body || ""; elide: Text.ElideRight
                        color: root.cGray; font.pixelSize: 10
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.reading = modelData }
                }
            }
        }
        Text { // trash (359,122)
            x: 359 - 6; y: 122 - 12; text: "🗑"; color: root.cGray; font.pixelSize: 10
            TapHandler { onTapped: root.hub.activate(root.card.id, "clear") }
        }
    }

    // ── reading view, height 236: one card (36,36)-(383,222) r11 as ref mail.webp ─────────────
    Rectangle {
        visible: !!root.reading
        x: 36; y: 36; width: 347; height: root.readH - 36 - 14; radius: 11; color: root.cCard
        Text { x: 14; y: 6; text: root.group ? (root.group.name || root.group.app || "") : ""; color: "#ffffff"; font.pixelSize: 12 }
        Text {
            x: parent.width - 14 - implicitWidth; y: 6; text: "返回"; color: root.cGray; font.pixelSize: 11
            TapHandler { onTapped: root.reading = null }
        }
        Text {
            x: parent.width - 70 - implicitWidth; y: 6; text: "阅读全文"; color: root.cGray; font.pixelSize: 11
            TapHandler { onTapped: root.hub.activate(root.card.id, "open:" + (root.group ? root.group.app : "")) }
        }
        Text {
            x: 14; width: parent.width - 28; y: 26
            text: root.reading ? (root.reading.summary || "") : ""; elide: Text.ElideRight
            color: "#ffffff"; font.pixelSize: 14; font.bold: true
        }
        Text { x: 14; y: 50; text: root.group ? (root.group.name || "") : ""; color: root.cGray; font.pixelSize: 10 }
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
