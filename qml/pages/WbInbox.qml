// WbInbox: the workbench's 消息 section: the unread count big on the left with 全部已读 and 打开 (the newest app); on
// the right a code waiting (验证码, a tap or 复制 copies it, 已复制 for a moment) and then one row per app with unread:
// its icon with the red count, its name and newest sender or chat, how long ago. A tap on an app opens it on that
// chat and marks it read (notify provider "open:<app>"). Bodies show only when providers.notify.show_body is on.
//   WbInbox { wb: page; inbox: [notifyCard]; otp: [otpCard] }
import QtQuick
import HxUi

import "workbench.js" as Wb

Item {
    id: root
    objectName: "wbInbox"
    required property Item wb
    property var inbox: []
    property var otp: []
    property string copied: ""
    // every app with unread, newest first across the notify cards, each with the card it came from
    readonly property var groups: {
        const a = []
        for (const c of inbox)
            for (const g of c.items || [])
                a.push({ card: c, g: g, at: g.rows && g.rows.length ? g.rows[0].at || 0 : 0 })
        return a.sort((x, y) => y.at - x.at)
    }
    readonly property int unread: Wb.unread({ inbox: inbox })
    readonly property bool bodyHidden: inbox.some(c => c.detail && c.detail.bodyHidden)
    readonly property var rows: otp.map(c => ({ otp: c })).concat(groups)

    function appIcon(g) {
        return (g.icon || "") + "|brand:" + HxBrands.brandFor(g.name || "") + "|bell"
    }
    function copy(c) {
        wb.act(c, "copy")
        copied = c.id
        copiedTimer.restart()
    }
    Timer { id: copiedTimer; interval: 1400; onTriggered: root.copied = "" }

    Item { // the left column under the switch
        x: 0
        y: root.wb.switchH + 2
        width: root.wb.leftW
        height: root.height - y
        WbHero {
            width: parent.width
            value: Wb.big(root.unread)
            caption: root.otp.length ? "验证码待复制" : "条未读"
            hot: root.otp.length > 0
            accent: root.wb.accent
            detail: root.groups.length ? root.groups.length + " 个应用" + (root.bodyHidden ? " · 正文隐藏" : "") : "没有新消息"
        }
        Row {
            anchors.bottom: parent.bottom
            width: parent.width
            spacing: 8
            WbPill {
                objectName: "wbInboxOpen"
                visible: root.groups.length > 0
                primary: true
                accent: root.wb.accent
                iconName: "external-link"
                text: "打开"
                tip: root.groups.length ? "打开 " + (root.groups[0].g.name || root.groups[0].g.app) : ""
                onClicked: root.wb.act(root.groups[0].card, "open:" + root.groups[0].g.app)
            }
            WbPill {
                objectName: "wbInboxClear"
                visible: root.inbox.length > 0
                iconName: "check"
                text: "全部已读"
                onClicked: root.inbox.forEach(c => root.wb.act(c, "clear"))
            }
        }
    }

    WbCard {
        x: root.wb.leftW + root.wb.gap
        width: root.width - x
        height: root.height
        model: root.rows
        empty: "没有未读消息"
        delegate: Item {
            id: row
            objectName: modelData.otp ? "wbOtpRow" : "wbInboxRow"
            required property var modelData
            readonly property var otp: modelData.otp || null
            readonly property var g: modelData.g || ({})
            readonly property var newest: g.rows && g.rows.length ? g.rows[0] : ({})
            width: ListView.view.width - (ListView.view.more ? 6 : 0)
            height: 32
            Rectangle {
                anchors.fill: parent
                radius: 8
                color: tap.pressed ? Qt.rgba(1, 1, 1, 0.12) : hover.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
            }
            Item { // the app's icon, its count on the top right corner
                id: glyph
                x: 4
                anchors.verticalCenter: parent.verticalCenter
                width: 22; height: 22
                CardIcon {
                    anchors.centerIn: parent
                    icon: row.otp ? (row.otp.icon || "") + "|key" : root.appIcon(row.g)
                    size: 20
                    radius: 5
                }
                UnreadBadge {
                    visible: !row.otp && count > 0
                    anchors.right: parent.right
                    anchors.rightMargin: -5
                    y: -4
                    count: row.g.unread || 0
                    ring: true
                    pixelSize: 8
                }
            }
            Text { // the code, or the app and its newest sender
                x: glyph.x + glyph.width + 8
                width: side.x - 8 - x
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.StyledText
                text: row.otp
                      ? "<font color='#8e8e93'>验证码 </font>" + (row.otp.value || "")
                      : "<b>" + (row.g.name || row.g.app || "") + "</b><font color='#8e8e93'> · </font>"
                        + String(row.newest.summary || "").replace(/&/g, "&amp;").replace(/</g, "&lt;")
                        + (row.newest.body ? "<font color='#8e8e93'>: " + String(row.newest.body).replace(/&/g, "&amp;").replace(/</g, "&lt;") + "</font>" : "")
                color: row.otp ? Theme.success : "#ffffff"
                font.pixelSize: 14
                font.family: row.otp ? Theme.fontMono : Theme.fontSans
                font.weight: row.otp ? Font.Bold : Font.Normal
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            Item {
                id: side
                anchors.right: parent.right
                anchors.rightMargin: 4
                height: parent.height
                width: row.otp ? copyBtn.width : when.width
                Text {
                    id: when
                    visible: !row.otp
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, row.width * 0.28)
                    text: Wb.ago(row.newest.at, root.wb.clock)
                    color: root.wb.muted
                    font.pixelSize: 12
                    font.features: { "tnum": 1 }
                    elide: Text.ElideRight
                }
                WbPill {
                    id: copyBtn
                    objectName: "wbOtpCopy"
                    visible: !!row.otp
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    implicitHeight: 22
                    primary: root.copied !== (row.otp ? row.otp.id : "")
                    accent: Theme.success
                    text: root.copied === (row.otp ? row.otp.id : "-") ? "已复制" : "复制"
                    onClicked: root.copy(row.otp)
                }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler {
                id: tap
                onTapped: row.otp ? root.copy(row.otp) : root.wb.act(row.modelData.card, "open:" + row.g.app)
            }
        }
    }
}
