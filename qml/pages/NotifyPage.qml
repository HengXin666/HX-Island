// NotifyPage: unread notifications per app (QQ, 微信, Telegram, Thunderbird ...): the app's icon and name, how many
// are unread, its newest summaries (bodies only when providers.notify.show_body is on; a verification code is
// already masked). A tap on an app opens it on the chat the newest notification is about and marks it read;
// 全部已读 clears everything.
//   NotifyPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    property var card
    property QtObject hub
    readonly property var groups: card.items || []
    readonly property int shownApps: 4
    spacing: Theme.space3

    function ago(at) {
        const s = Math.max(0, Math.round((Date.now() - at) / 1000))
        if (s < 60)
            return "刚刚"
        if (s < 3600)
            return Math.floor(s / 60) + " 分钟前"
        const d = new Date(at)
        return String(d.getHours()).padStart(2, "0") + ":" + String(d.getMinutes()).padStart(2, "0")
    }

    PageHeader {
        Layout.fillWidth: true
        icon: "inbox"
        title: "通知"
        subtitle: root.card.value + " 条未读 · " + root.groups.length + " 个应用"
    }
    Repeater {
        model: root.groups.slice(0, root.shownApps)
        Item {
            id: group
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: row.implicitHeight
            opacity: tap.pressed ? 0.6 : 1
            RowLayout {
                id: row
                width: parent.width
                spacing: Theme.space3
                CardIcon {
                    Layout.alignment: Qt.AlignTop
                    icon: (group.modelData.icon || "") + "|brand:" + HxBrands.brandFor(group.modelData.name || "") + "|bell"
                    size: 28
                    radius: 7
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.space2
                        Text {
                            Layout.fillWidth: true
                            text: group.modelData.name || group.modelData.app
                            color: "#ffffff"
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        Text {
                            text: group.modelData.rows && group.modelData.rows.length ? root.ago(group.modelData.rows[0].at) : ""
                            color: Qt.rgba(1, 1, 1, 0.45)
                            font.pixelSize: Theme.fontCaption
                        }
                        Rectangle { // the unread count
                            implicitWidth: Math.max(18, count.implicitWidth + 10)
                            implicitHeight: 18
                            radius: 9
                            color: Theme.brand
                            Text {
                                id: count
                                anchors.centerIn: parent
                                text: group.modelData.unread > 99 ? "99+" : group.modelData.unread
                                color: "#000000"
                                font.pixelSize: Theme.fontCaption
                                font.weight: Font.DemiBold
                                font.features: { "tnum": 1 }
                            }
                        }
                    }
                    Repeater {
                        model: group.modelData.rows || []
                        ColumnLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                Layout.fillWidth: true
                                text: modelData.summary
                                color: Qt.rgba(1, 1, 1, 0.72)
                                font.pixelSize: Theme.fontSmall
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                visible: text !== ""
                                text: modelData.body || ""
                                color: Qt.rgba(1, 1, 1, 0.5)
                                font.pixelSize: Theme.fontSmall
                                elide: Text.ElideRight
                                maximumLineCount: 2
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { id: tap; onTapped: root.hub.activate(root.card.id, "open:" + group.modelData.app) }
        }
    }
    Text {
        visible: root.groups.length > root.shownApps
        text: "还有 " + (root.groups.length - root.shownApps) + " 个应用"
        color: Qt.rgba(1, 1, 1, 0.45)
        font.pixelSize: Theme.fontSmall
    }
    ActionBar {
        Layout.fillWidth: true
        actions: root.card.actions || []
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
}
