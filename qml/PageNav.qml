// PageNav: the expanded island's frame, drawn over the page (HX-Island#80 spec §2, after 岛仔's classic island):
// the top bar (the page's two-colour name, the battery ring + date + bold time, the song bars + the settings gear),
// the ‹ › discs at the sides of the content area and the page dots at the bottom, one per page, the current one a
// white 20 x 6 capsule. It draws no page content and holds no state: the view says where it is, it says what was
// pressed.
//   PageNav { titleParts: ["番茄", "专注"]; accent: "#fd685c"; keys: ["music", "focus"]; currentKey: "focus"
//             onStep: d => ...; onDotPressed: key => ... }
import QtQuick
import HxUi
import "island.js" as Island

Item {
    id: root
    objectName: "pageNav"
    property var titleParts: []
    property color accent: "#ffffff"
    property var keys: []          // the pages, one dot each
    property string currentKey: "" // the page shown ("" during a transient activity: no dot is current)
    property bool arrows: true
    property bool dots: true
    property int battery: -1       // percent, -1: no battery ring
    property bool playing: false   // a song plays: the bars in the top bar move
    property bool hoverSwitch: false // hovering a dot 200 ms switches to its page
    // the content area the arrows centre on (IslandSurface/ExpandedView geometry)
    property real contentY: 38
    property real contentH: 110
    property real dotsY: 163
    signal step(int delta)
    signal dotPressed(string key)
    signal settingsPressed()

    // the clock: read while open only, once a minute on the minute
    property var fixedNow: null // shots: the clock reads this instead
    property date live: new Date()
    readonly property date now: fixedNow ? fixedNow : live
    readonly property var weekdays: ["周日", "周一", "周二", "周三", "周四", "周五", "周六"]
    Timer {
        running: root.visible && !root.fixedNow
        repeat: true
        interval: 60000 - Date.now() % 60000 + 50
        onTriggered: {
            root.live = new Date()
            interval = 60000 - Date.now() % 60000 + 50
        }
    }
    onVisibleChanged: if (visible) live = new Date()

    Row { // the page's name: first part white, second in the page's colour, 16 bold
        id: title
        objectName: "pageTitle"
        x: 22
        y: 20 - height / 2
        spacing: 0
        Text {
            objectName: "pageTitleLead"
            text: root.titleParts.length > 0 ? root.titleParts[0] : ""
            color: "#ffffff"
            font.pixelSize: Island.style.title
            font.weight: Font.Bold
        }
        Text {
            objectName: "pageTitleAccent"
            text: root.titleParts.length > 1 ? root.titleParts[1] : ""
            color: root.accent
            font.pixelSize: Island.style.title
            font.weight: Font.Bold
        }
    }

    Row { // centre: battery ring, date, bold time; never over the name or the icons on the right
        id: clock
        objectName: "topClock"
        readonly property real free: status.x - (title.x + title.width) - 24
        x: Math.max(title.x + title.width + 12, Math.min((root.width - width) / 2, status.x - width - 12))
        y: 20 - height / 2
        spacing: 8
        visible: free >= width
        BatteryRing {
            visible: root.battery >= 0
            percent: root.battery
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: (root.now.getMonth() + 1) + "月" + root.now.getDate() + "日 " + root.weekdays[root.now.getDay()]
            color: Island.style.date
            font.pixelSize: Island.style.meta
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: Qt.formatTime(root.now, "hh:mm")
            color: "#ffffff"
            font.pixelSize: Island.style.body
            font.weight: Font.Bold
            font.features: { "tnum": 1 }
        }
    }

    Row { // right: the song bars and the settings gear
        id: status
        anchors.right: parent.right
        anchors.rightMargin: 18
        y: 20 - height / 2
        spacing: 10
        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: "audio-lines"
            size: 16
            color: "#ffffff"
            opacity: root.playing ? 1 : 0.55
        }
        GlyphButton {
            objectName: "settingsButton"
            anchors.verticalCenter: parent.verticalCenter
            iconName: "settings"
            size: 15
            color: "#ffffff"
            opacity: 0.7
            tip: "设置"
            onClicked: root.settingsPressed()
        }
    }

    Repeater { // ‹ ›: 22 px dark discs at the content area's sides
        model: root.arrows ? [-1, 1] : []
        Rectangle {
            id: disc
            required property int modelData
            objectName: modelData < 0 ? "pagePrev" : "pageNext"
            width: 22; height: 22; radius: 11
            x: modelData < 0 ? 9 : root.width - 9 - width
            y: root.contentY + (root.contentH - height) / 2
            color: arrowHover.hovered ? Qt.lighter(Island.style.arrow, 1.5) : Island.style.arrow
            scale: arrowTap.pressed ? 0.92 : 1
            Icon {
                anchors.centerIn: parent
                anchors.horizontalCenterOffset: disc.modelData * 0.5
                name: disc.modelData < 0 ? "chevron-left" : "chevron-right"
                size: 15
                color: "#ffffff"
            }
            HoverHandler { id: arrowHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { id: arrowTap; margin: 6; onTapped: root.step(disc.modelData) }
        }
    }

    Row { // the page dots: 6 px grey, the current page a white 20 x 6 capsule, 5 apart
        id: dotRow
        objectName: "pageDots"
        visible: root.dots && root.keys.length > 1
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.dotsY - 3
        spacing: 5
        Repeater {
            model: root.keys
            Rectangle {
                id: dot
                required property string modelData
                objectName: "pageDot"
                readonly property bool current: modelData === root.currentKey
                width: current ? 20 : 6
                height: 6
                radius: 3
                color: current ? "#ffffff" : dotHover.hovered ? Qt.lighter(Island.style.dot, 1.4) : Island.style.dot
                Behavior on width { enabled: !Theme.reducedMotion; NumberAnimation { duration: 340; easing.type: Easing.OutCubic } }
                HoverHandler {
                    id: dotHover
                    cursorShape: Qt.PointingHandCursor
                    onHoveredChanged: if (hovered && root.hoverSwitch && !dot.current) hoverTimer.restart()
                                      else if (!hovered) hoverTimer.stop()
                }
                Timer { id: hoverTimer; interval: 200; onTriggered: if (dotHover.hovered) root.dotPressed(dot.modelData) }
                TapHandler { margin: 4; onTapped: root.dotPressed(dot.modelData) }
            }
        }
    }
}
