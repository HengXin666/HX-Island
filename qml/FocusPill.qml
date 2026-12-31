// FocusPill: the focus run on the compact island (岛仔's focus_bar): a small ring of the phase and the time left as
// mm:ss in its colour, brand while working, green on a break. Ticks once a second while it is on screen only.
//   FocusPill { card: activity; shown: root.shown }
import QtQuick
import HxUi

import "agenda.js" as Agenda

Row {
    id: root
    objectName: "focusPill"
    property var card: ({})
    property bool shown: true
    readonly property var run: (card && card.detail) || ({})
    readonly property color ink: run.phase === "break" ? Theme.success : Theme.brand
    property real clock: Date.now()
    spacing: 6

    Timer {
        interval: 1000
        repeat: true
        running: root.shown && root.visible && root.run.endsAt > 0
        onTriggered: root.clock = Date.now()
    }
    ProgressRing {
        anchors.verticalCenter: parent.verticalCenter
        value: root.card ? root.card.progress : 0
        size: 16
        thickness: 2.5
        color: root.ink
    }
    Text {
        anchors.verticalCenter: parent.verticalCenter
        text: Agenda.mmss(Agenda.leftMs(root.run, root.clock))
        color: root.ink
        font.pixelSize: Theme.fontSmall
        font.weight: Font.DemiBold
        font.features: { "tnum": 1 }
    }
}
