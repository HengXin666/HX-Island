// OsdPage: a system notice (osd provider), a transient activity: it takes the island for a moment and gets no page
// dot. Laid out as 岛仔's HUD (app.rs HUD_W 260 x 38, Bluetooth 260 x 48; extras.rs draw_notice / draw_volume_hud;
// here at 520/419): the glyph centred at 30, then
// - volume, brightness: the 186 px level track from 60 and the number (静音) at the right;
// - a lock key, the input method, power, battery: the name 14 semibold from 60 (112 px, elided) and the state 13 at
//   the right (已开启 green, else grey; the input method's name; the level with a battery outline);
// - Bluetooth: the device glyph in a 35 px disc (blue connected, the level's colour when low, grey gone), the name
//   bold over its state grey, the battery outline and level at the right.
// card.detail.osd says which: volume | mute | brightness | lock | im | power | battery | bt
//   OsdPage { card: root.notice }
import QtQuick
import QtQuick.Layouts
import HxUi

Item {
    id: root
    property var card: null
    readonly property bool isTransient: true // "transient" is a reserved word in QML: the frame reads isTransient
    readonly property var titleParts: ["系统", "提示"]
    readonly property color accent: type === "bt" ? Theme.info : "#ffffff"
    readonly property var d: card && card.detail ? card.detail : ({})
    readonly property string type: d.osd || ""
    readonly property int level: d.level !== undefined ? d.level : (card && card.progress >= 0 ? Math.round(card.progress * 100) : -1)
    readonly property bool track: type === "volume" || type === "mute" || type === "brightness"
    readonly property bool battery: (type === "power" || type === "battery" || type === "bt") && level >= 0
    readonly property bool bt: type === "bt"
    readonly property bool low: card ? card.urgency >= 2 : false
    readonly property bool on: !!card && card.active === true
    readonly property color grey: "#b2b2ba" // 岛仔 theme::GRAY
    readonly property color green: "#30d158" // 岛仔 theme::GREEN
    // 岛仔's bands (bluetooth_ui level_color): >= 50 green, 20-49 yellow, 10-19 orange, below 10 red
    function levelColor(p) {
        return p >= 50 ? green : p >= 20 ? Theme.warning : p >= 10 ? Theme.latencySlow : Theme.destructive
    }
    readonly property color tint: type === "lock" ? (on ? green : grey)
                                : type === "power" ? (on ? green : "#ffffff")
                                : type === "battery" ? levelColor(level)
                                : "#ffffff"
    readonly property string title: type === "lock" ? (d.name || card.title || "")
                                  : type === "im" ? "输入语言"
                                  : type === "power" ? (on ? "电源已连接" : "电池供电")
                                  : bt ? (d.name || card.title || "")
                                  : card ? card.title || "" : ""
    readonly property string stateText: type === "lock" ? (on ? "已开启" : "已关闭")
                                  : type === "im" ? (card.title || "")
                                  : type === "mute" ? "静音"
                                  : bt ? (d.state || "")
                                  : level >= 0 ? level + "%" : ""
    readonly property color stateColor: type === "lock" && on ? green
                                      : type === "battery" ? levelColor(level)
                                      : track && type !== "mute" ? "#ffffff"
                                      : grey
    implicitWidth: 322
    implicitHeight: bt ? 60 : 47

    TextMetrics { id: widest; text: "100%"; font.pixelSize: Theme.fontBody; font.features: { "tnum": 1 } }

    Item { // the glyph: centred at 30 (岛仔 24), the input method's letter box, or the Bluetooth disc
        id: glyph
        x: 30 - width / 2
        anchors.verticalCenter: parent.verticalCenter
        width: root.bt ? 35 : 26
        height: width
        Icon {
            anchors.centerIn: parent
            visible: root.type !== "im" && !root.bt
            name: root.card ? root.card.icon || "" : ""
            size: 23
            color: root.tint
            strokeWidth: 2
        }
        Rectangle {
            visible: root.type === "im"
            anchors.centerIn: parent
            width: Math.max(25, badge.implicitWidth + 9); height: 21; radius: 5
            color: "transparent"
            border.width: 1.5
            border.color: root.grey
            Text {
                id: badge
                anchors.centerIn: parent
                text: root.d.badge || "Aa"
                color: "#ffffff"
                font.pixelSize: text.length > 1 ? 11 : 14
                font.weight: Font.DemiBold
            }
        }
        Rectangle {
            visible: root.bt
            anchors.fill: parent
            radius: width / 2
            color: root.d.state === "已断开" ? "#5f5f5f" : root.low ? root.levelColor(root.level) : "#0a84ff"
            Icon { anchors.centerIn: parent; name: root.card ? root.card.icon || "" : ""; size: 19; color: "#ffffff"; strokeWidth: 2.2 }
        }
    }

    RowLayout {
        anchors.left: parent.left
        anchors.leftMargin: root.bt ? 61 : 60
        anchors.right: parent.right
        anchors.rightMargin: 18
        anchors.verticalCenter: parent.verticalCenter
        spacing: 10

        Rectangle { // volume, brightness: 岛仔's 150 px track, at 520/419
            visible: root.track
            Layout.preferredWidth: 186
            Layout.maximumWidth: 186
            Layout.fillWidth: true
            Layout.preferredHeight: 6
            radius: 3
            color: Qt.rgba(1, 1, 1, 0.14)
            Rectangle {
                visible: root.type !== "mute" && root.level > 0
                width: Math.max(parent.height, parent.width * Math.max(0, Math.min(1, root.level / 100)))
                height: parent.height; radius: parent.radius
                color: "#ffffff"
                Behavior on width { enabled: !Theme.reducedMotion; NumberAnimation { duration: Theme.durFast; easing.type: Easing.OutCubic } }
            }
        }
        Item { visible: root.track; Layout.fillWidth: true }
        ColumnLayout { // the name, and under it the Bluetooth state
            visible: !root.track
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.maximumWidth: root.bt ? 100000 : 112
            spacing: 1
            Text {
                Layout.fillWidth: true
                text: root.title
                textFormat: Text.PlainText
                color: root.type === "battery" ? root.levelColor(root.level) : "#ffffff"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            Text {
                visible: root.bt && text !== ""
                Layout.fillWidth: true
                text: root.stateText
                textFormat: Text.PlainText
                color: root.grey
                font.pixelSize: Theme.fontBody
                elide: Text.ElideRight
                maximumLineCount: 1
            }
        }
        Item { visible: !root.track && !root.bt; Layout.fillWidth: true }

        Item { // a battery outline whose fill takes the level's colour (岛仔 15 x 8)
            visible: root.battery
            Layout.preferredWidth: 22
            Layout.preferredHeight: 10
            Rectangle {
                width: 19; height: 10; radius: 3
                color: "transparent"
                border.width: 1.2
                border.color: "#afafaf"
                Rectangle {
                    x: 2.5; y: 2.5
                    width: Math.max(root.level > 0 ? 1.5 : 0, 14 * Math.max(0, Math.min(1, root.level / 100)))
                    height: 5; radius: 1.2
                    color: root.levelColor(root.level)
                }
            }
            Rectangle { x: 19.5; y: 3; width: 2; height: 4; radius: 0.8; color: "#afafaf" }
        }
        Text { // the number, the state, the input method's name
            readonly property string shown: root.bt ? (root.level >= 0 ? root.level + "%" : "") : root.stateText
            visible: shown !== ""
            Layout.minimumWidth: root.type === "im" ? 0 : Math.ceil(widest.advanceWidth)
            Layout.maximumWidth: root.type === "im" ? 150 : 90
            text: shown
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignRight
            color: root.bt ? "#ffffff" : root.stateColor
            font.pixelSize: Theme.fontBody
            font.weight: root.bt || root.battery ? Font.DemiBold : Font.Normal
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
