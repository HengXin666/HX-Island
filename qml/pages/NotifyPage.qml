// NotifyPage: unread notifications grouped per app (QQ, 微信, Telegram, Thunderbird ...), as 岛仔's inbox. One tile
// per app for the two newest apps: its icon with a red unread badge, its name, then its newest rows, each the sender
// or chat (elided) with its own time and, when providers.notify.show_body is on, two lines of the body (a
// verification code is already masked; one row per app then, so the page stays under 300 px). The other apps are a
// strip of icons with their badges. The header says 正文已隐藏 when bodies are off. A tap on an app opens it on the
// chat its newest notification is about and marks it read; 全部已读 clears everything. Every text is width-bound and
// elided (frame spec #54 section 3).
//   NotifyPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

RowLayout {
    id: root
    property var card
    property QtObject hub
    readonly property var groups: card.items || []
    readonly property bool bodyHidden: !!(card.detail && card.detail.bodyHidden)
    readonly property int shownApps: 2
    readonly property int shownRows: bodyHidden ? 2 : 1
    readonly property var rest: groups.slice(shownApps)
    readonly property real unreadW: 40.0    // daozai src/app.rs:239 UNREAD_W
    readonly property real unreadGap: 8.0   // daozai src/app.rs:240 UNREAD_GAP
    readonly property real unreadSlot: 36.0 // daozai src/app.rs:241 UNREAD_SLOT
    // one entry per account, numbered when one app has several (daozai src/app.rs unread_tag)
    readonly property var accounts: {
        const out = []
        for (const g of groups) {
            const n = Math.max(1, Math.min(g.accounts ? g.accounts.length : 1, 9))
            for (let k = 0; k < n; ++k)
                out.push({ g: g, tag: n > 1 ? String(k + 1) : "" })
        }
        return out
    }
    spacing: unreadGap

    // "刚刚", "12 分钟前", "09:41" today, "昨天", "1月4日"
    function ago(at) {
        if (!at)
            return ""
        const s = Math.max(0, Math.round((Date.now() - at) / 1000))
        if (s < 60)
            return "刚刚"
        if (s < 3600)
            return Math.floor(s / 60) + " 分钟前"
        const d = new Date(at)
        const today = new Date()
        if (d.toDateString() === today.toDateString())
            return String(d.getHours()).padStart(2, "0") + ":" + String(d.getMinutes()).padStart(2, "0")
        const yesterday = new Date(today.getFullYear(), today.getMonth(), today.getDate() - 1)
        if (d.toDateString() === yesterday.toDateString())
            return "昨天"
        return (d.getMonth() + 1) + "月" + d.getDate() + "日"
    }
    function appIcon(g, fallback) {
        return (g.icon || "") + "|brand:" + HxBrands.brandFor(g.name || "") + "|" + fallback
    }
    function open(g) { root.hub.activate(root.card.id, "open:" + g.app) }

  ColumnLayout {
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop
    spacing: Theme.space2
    PageHeader {
        Layout.fillWidth: true
        icon: "inbox"
        title: "通知"
        subtitle: (root.card.value || "0") + " 条未读 · " + root.groups.length + " 个应用" + (root.bodyHidden ? " · 正文已隐藏" : "")
    }

    Repeater {
        model: root.groups.slice(0, root.shownApps)
        Rectangle { // one app
            id: group
            required property var modelData
            readonly property var rows: (modelData.rows || []).slice(0, root.shownRows)
            Layout.fillWidth: true
            implicitHeight: body.implicitHeight + 2 * Theme.space3
            radius: Theme.radiusMd
            color: hover.hovered ? "#1f1f22" : "#161618"
            opacity: tap.pressed ? 0.7 : 1
            Behavior on color { enabled: !Theme.reducedMotion; ColorAnimation { duration: Theme.durFast } }

            RowLayout {
                id: body
                anchors.fill: parent
                anchors.margins: Theme.space3
                spacing: Theme.space3
                Item { // the icon, its badge on the top right corner
                    Layout.alignment: Qt.AlignTop
                    implicitWidth: 32
                    implicitHeight: 32
                    CardIcon {
                        y: 3
                        icon: root.appIcon(group.modelData, "bell")
                        size: 28
                        radius: 7
                    }
                    UnreadBadge {
                        anchors.right: parent.right
                        anchors.rightMargin: -6
                        y: -3
                        count: group.modelData.unread || 0
                        ring: true
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 3
                    Text {
                        Layout.fillWidth: true
                        text: group.modelData.name || group.modelData.app || ""
                        color: "#ffffff"
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                        maximumLineCount: 1
                    }
                    Repeater {
                        model: group.rows
                        ColumnLayout {
                            id: line
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 1
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space2
                                Text { // the sender or chat
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: line.modelData.summary || ""
                                    color: Qt.rgba(1, 1, 1, 0.85)
                                    font.pixelSize: Theme.fontSmall
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                }
                                Text {
                                    Layout.maximumWidth: line.width * 0.4
                                    text: root.ago(line.modelData.at)
                                    elide: Text.ElideRight
                                    color: Qt.rgba(1, 1, 1, 0.55)
                                    font.pixelSize: Theme.fontCaption
                                    font.features: { "tnum": 1 }
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                visible: text !== ""
                                text: line.modelData.body || ""
                                color: Qt.rgba(1, 1, 1, 0.6)
                                font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap // CJK breaks anywhere, Latin words stay whole
                                maximumLineCount: 2
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler { id: tap; onTapped: root.open(group.modelData) }
        }
    }

    RowLayout { // the other apps: icons with their badges, each opens its app
        Layout.fillWidth: true
        Layout.leftMargin: Theme.space3
        visible: root.rest.length > 0
        spacing: Theme.space2
        Repeater {
            model: root.rest.slice(0, 6)
            Item {
                id: other
                required property var modelData
                implicitWidth: 28
                implicitHeight: 26
                opacity: otherTap.pressed ? 0.6 : 1
                CardIcon {
                    y: 4
                    icon: root.appIcon(other.modelData, "bell")
                    size: 20
                    radius: 5
                }
                UnreadBadge {
                    anchors.right: parent.right
                    anchors.rightMargin: -4
                    count: other.modelData.unread || 0
                    ring: true
                    pixelSize: Theme.fontCaption - 2
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler { id: otherTap; onTapped: root.open(other.modelData) }
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: "还有 " + root.rest.length + " 个应用"
            color: Qt.rgba(1, 1, 1, 0.55)
            font.pixelSize: Theme.fontCaption
            elide: Text.ElideRight
        }
    }

    ActionBar {
        Layout.fillWidth: true
        actions: root.card.actions || []
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
  }

    Rectangle { // 展开：贴在面板外侧、顶端对齐的竖向胶囊；一个是圆，两个是短胶囊，三个及以上与面板等高
        id: capsule
        objectName: "unreadCapsule"
        visible: root.accounts.length > 0
        Layout.alignment: Qt.AlignTop
        Layout.preferredWidth: root.unreadW
        Layout.preferredHeight: root.accounts.length >= 3 ? Math.max(root.height, 4 + root.unreadSlot * 3)
                                                         : 4 + root.unreadSlot * root.accounts.length
        radius: root.unreadW / 2
        color: "#000000"
        clip: true
        Flickable {
            anchors.fill: parent
            anchors.topMargin: 2
            anchors.bottomMargin: 2
            contentHeight: root.unreadSlot * root.accounts.length
            interactive: contentHeight > height
            Column {
                Repeater {
                    model: root.accounts
                    Item {
                        required property var modelData
                        width: root.unreadW
                        height: root.unreadSlot
                        CardIcon {
                            anchors.centerIn: parent
                            icon: root.appIcon(modelData.g, "bell")
                            size: 20
                            radius: 5
                        }
                        UnreadBadge { // dot at (x+10, cy-9), account chip at (x+10, cy+8.5)
                            x: parent.width / 2 + 10 - dotR
                            y: parent.height / 2 - 9 - dotR
                            count: 1
                            tag: modelData.tag
                        }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: root.open(modelData.g) }
                    }
                }
            }
        }
    }
}
