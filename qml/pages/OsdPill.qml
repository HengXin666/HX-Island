// OsdPill: a system notice over the pill (osd provider), laid out like 岛仔's HUD: a fixed-width pill, the glyph at
// the left, what changed in the middle (a level track for volume and brightness, else the title) and the state at the
// right (the number at a fixed width, a battery glyph, 已开启). Long input method and device names elide.
// card.detail.osd says which: volume | mute | brightness | lock | im | power | battery | bt
//   OsdPill { card: root.notice }
import QtQuick
import QtQuick.Layouts
import HxUi

Item {
    id: root
    property var card: null
    readonly property var d: card && card.detail ? card.detail : ({})
    readonly property string type: d.osd || ""
    readonly property int level: d.level !== undefined ? d.level : (card && card.progress >= 0 ? Math.round(card.progress * 100) : -1)
    readonly property bool track: type === "volume" || type === "mute" || type === "brightness"
    readonly property bool battery: (type === "power" || type === "battery" || type === "bt") && level >= 0
    readonly property bool low: card ? card.urgency >= 2 : false
    readonly property color muted: Qt.rgba(1, 1, 1, 0.55)
    // 岛仔's bands (bluetooth_ui level_color): >= 50 green, 20-49 yellow, 10-19 orange, below 10 red
    function levelColor(p) {
        return p >= 50 ? Theme.success : p >= 20 ? Theme.warning : p >= 10 ? Theme.latencySlow : Theme.destructive
    }
    readonly property color tint: type === "lock" ? (card.active ? Theme.success : "#ffffff")
                                : type === "power" ? (card.active ? Theme.success : "#ffffff")
                                : type === "battery" ? levelColor(level)
                                : "#ffffff"
    readonly property string title: type === "lock" ? (d.name || "") : type === "im" ? "输入法"
                                  : type === "power" ? (card.active ? "已接通电源" : "使用电池")
                                  : type === "bt" ? (d.name || card.title || "")
                                  : card ? card.title || "" : ""
    readonly property string stateText: type === "lock" ? (card.active ? "已开启" : "已关闭")
                                  : type === "im" ? (card.title || "")
                                  : type === "mute" ? "静音"
                                  : type === "bt" && level < 0 ? (d.state || "")
                                  : level >= 0 ? level + "%" : ""
    readonly property color stateColor: type === "lock" && card.active ? Theme.success
                                      : type === "mute" || (type === "bt" && level < 0) ? muted
                                      : type === "battery" ? levelColor(level)
                                      : "#ffffff"
    implicitWidth: 260 // 岛仔 HUD_W
    implicitHeight: 36

    TextMetrics { id: widest; text: "100%"; font.pixelSize: Theme.fontSmall; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 16
        spacing: 10

        Item { // the glyph: 22 px, the input method's letter box, or the Bluetooth device in its coloured disc
            Layout.preferredWidth: 22
            Layout.preferredHeight: 22
            Icon {
                anchors.centerIn: parent
                visible: root.type !== "im" && root.type !== "bt"
                name: root.card ? root.card.icon || "" : ""
                size: 19
                color: root.tint
            }
            Rectangle {
                visible: root.type === "im"
                anchors.centerIn: parent
                width: Math.max(22, badge.implicitWidth + 8); height: 18; radius: 4
                color: "transparent"
                border.width: 1.2
                border.color: root.muted
                Text {
                    id: badge
                    anchors.centerIn: parent
                    text: root.d.badge || "Aa"
                    color: "#ffffff"
                    font.pixelSize: text.length > 1 ? Theme.fontCaption - 1 : Theme.fontSmall
                    font.weight: Font.DemiBold
                }
            }
            Rectangle {
                visible: root.type === "bt"
                anchors.centerIn: parent
                width: 24; height: 24; radius: 12
                color: root.d.state === "已断开" ? Qt.rgba(1, 1, 1, 0.22) : root.low ? root.levelColor(root.level) : Theme.info
                Icon { anchors.centerIn: parent; name: root.card ? root.card.icon || "" : ""; size: 14; color: "#ffffff"; strokeWidth: 2.2 }
            }
        }

        Rectangle { // volume, brightness: the level fills the middle (岛仔's 150 px track)
            visible: root.track
            Layout.fillWidth: true
            Layout.preferredHeight: 5
            radius: 2.5
            color: Qt.rgba(1, 1, 1, 0.22)
            Rectangle {
                width: root.type === "mute" ? 0 : Math.max(parent.height, parent.width * Math.max(0, Math.min(1, root.level / 100)))
                visible: root.type !== "mute" && root.level > 0
                height: parent.height; radius: parent.radius
                color: "#ffffff"
                Behavior on width { enabled: !Theme.reducedMotion; NumberAnimation { duration: Theme.durFast; easing.type: Easing.OutCubic } }
            }
        }
        Text {
            visible: !root.track
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: root.title
            textFormat: Text.PlainText
            color: root.type === "battery" ? root.levelColor(root.level) : "#ffffff"
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }

        Item { // a battery outline whose fill takes the level's colour
            visible: root.battery
            Layout.preferredWidth: 20
            Layout.preferredHeight: 10
            Rectangle {
                width: 18; height: 10; radius: 3
                color: "transparent"
                border.width: 1.2
                border.color: Qt.rgba(1, 1, 1, 0.7)
                Rectangle {
                    x: 2; y: 2
                    width: Math.max(root.level > 0 ? 1.5 : 0, 14 * Math.max(0, Math.min(1, root.level / 100)))
                    height: 6; radius: 1.5
                    color: root.levelColor(root.level)
                }
            }
            Rectangle { x: 18.5; y: 3; width: 1.5; height: 4; radius: 0.75; color: Qt.rgba(1, 1, 1, 0.7) }
        }
        Text {
            visible: text !== ""
            Layout.minimumWidth: root.type === "im" ? 0 : Math.ceil(widest.advanceWidth)
            Layout.maximumWidth: root.type === "im" ? 130 : 80
            text: root.stateText
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignRight
            color: root.stateColor
            font.pixelSize: Theme.fontSmall
            font.weight: root.type === "im" ? Font.Normal : Font.DemiBold
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
