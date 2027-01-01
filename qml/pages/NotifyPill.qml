// NotifyPill: the live part of the compact pill for unread notifications, as 岛仔's collapsed unread stack: one icon
// per source app (newest first), 22 px apart, each with a small red dot on its top right and no number.
//   NotifyPill { card: activity }
import QtQuick
import HxUi

Item {
    id: root
    property var card
    readonly property real unreadStep: 22.0          // daozai src/app.rs:243 unread_step
    readonly property real barH: 28.0                 // daozai bar height used by the stack (y centre 14)
    readonly property real collapsedIconScale: 0.85   // daozai src/messenger.rs:47 collapsed_icon_scale
    readonly property real dotR: 2.6                  // daozai src/app.rs draw_unread_stack c.circle(x+8,y-7,2.6)
    readonly property color dotColor: Qt.rgba(255 / 255, 59 / 255, 48 / 255, 1) // daozai src/app.rs Color32::from_rgb(255,59,48)
    // the pill's left side already shows the newest source (Island.lead: card.app / card.icon): the stack lists the
    // other apps only, so 微信 is not drawn twice (blind review C #10)
    readonly property var sources: (card && card.items ? card.items : []).filter(it => !(it && ((card.app && it.app === card.app) || (card.icon && it.icon === card.icon))))
    implicitWidth: sources.length === 0 ? 0 : 32 + unreadStep * (sources.length - 1) // daozai src/app.rs unread_stack_len
    implicitHeight: barH

    Repeater {
        model: root.sources
        Item {
            required property var modelData
            required property int index
            readonly property real cx: 16 + root.unreadStep * index
            x: cx - 12; y: 14 - 12; width: 24; height: 24
            CardIcon {
                anchors.centerIn: parent
                icon: (modelData.icon || "") + "|brand:" + HxBrands.brandFor(modelData.name || "") + "|bell"
                size: Math.round(22 * root.collapsedIconScale)
                radius: 4
            }
            Rectangle { // 每个来源图标右上角一个小红点，不显示数字
                x: 12 + 8 - root.dotR; y: 12 - 7 - root.dotR
                width: 2 * root.dotR; height: width; radius: root.dotR
                color: root.dotColor
            }
        }
    }
}
