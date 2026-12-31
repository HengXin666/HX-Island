// FocusPage: the focus run (agenda/focus) as 岛仔's focus page: a large ring of the phase with the timer glyph in it,
// the time left as a big mm:ss beside it with what the phase is, then the card's actions (结束 / 再来一轮). Work is
// the brand colour, a break is green. The countdown moves once a second while the page is on screen only.
//   FocusPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island
import "agenda.js" as Agenda

ColumnLayout {
    id: root
    objectName: "focusPage"
    property var card
    property QtObject hub
    readonly property var run: card.detail || ({})
    readonly property bool resting: run.phase === "break"
    readonly property color ink: resting ? Theme.success : Theme.brand
    readonly property real leftMs: Agenda.leftMs(run, clock)
    readonly property real total: (run.totalMin || 0) * 60000
    readonly property real progress: total > 0 && (run.endsAt > 0 || run.leftSec >= 0) ? 1 - leftMs / total : card.progress
    property real clock: Date.now()
    spacing: Theme.space3

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.run.endsAt > 0
        onTriggered: root.clock = Date.now()
    }

    PageHeader {
        Layout.fillWidth: true
        icon: Island.glyph(root.card)
        tint: root.ink
        title: root.card.title || "专注中"
        subtitle: root.card.subtitle || ""
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: Theme.space1
        spacing: Theme.space5
        Item {
            implicitWidth: 76; implicitHeight: 76
            ProgressRing {
                objectName: "focusRing"
                anchors.fill: parent
                size: 76
                thickness: 6
                value: Math.max(0, Math.min(1, root.progress))
                color: root.ink
                trackColor: Qt.rgba(root.ink.r, root.ink.g, root.ink.b, 0.18)
            }
            Icon {
                anchors.centerIn: parent
                name: "timer"
                size: 26
                color: "#ffffff"
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 80
            spacing: 2
            Text {
                objectName: "focusCountdown"
                Layout.fillWidth: true
                text: Agenda.mmss(root.leftMs)
                color: root.resting ? root.ink : "#ffffff"
                font.pixelSize: Theme.fontDisplay + 6
                font.weight: Font.Bold
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: (root.resting ? "休息时间" : "专注时间") + (root.run.totalMin ? " · 共 " + root.run.totalMin + " 分钟" : "")
                color: Qt.rgba(1, 1, 1, 0.55)
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
            }
        }
    }

    ActionBar {
        Layout.fillWidth: true
        actions: root.card.actions || []
        onTriggered: id => { if (root.hub) root.hub.activate(root.card.id, id) }
    }
}
