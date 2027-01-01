// FocusPage: 番茄专注, laid out as 岛仔's focus page (docs/images/focus.png) inside the frame's content area: at the
// left the phase's ring (a soft halo, the progress arc, the stopwatch glyph in it), at the right the time left as the
// big mm:ss with the reset button beside it and what the phase is under it, then the capsules 专注 / start-stop /
// 休息. Work is red, a break green. The page is there while idle too: the card is agenda/today then and the run its
// detail.focus (phase "idle": the full work length, nothing counts down). The countdown moves once a second while
// the page is on screen and a run is going only.
//   FocusPage { card: cards["agenda/focus"] or {}; cardById: cards; hub: Hub }
import QtQuick
import QtQuick.Shapes
import HxUi

import "agenda.js" as Agenda
import "island.js" as Island

Item {
    id: root
    objectName: "focusPage"
    property var card: ({})
    property var cardById: ({}) // the frame's cards: agenda/today holds the idle run while no focus card is up
    property QtObject hub
    readonly property var titleParts: ["番茄", "专注"]
    readonly property color accent: resting ? Theme.success : Island.pageDefs.focus.accent
    // agenda/focus carries the run as its detail, agenda/today as detail.focus (the frame's empty stop gives {})
    readonly property var source: card && card.id ? card : cardById["agenda/today"] || ({})
    readonly property var run: {
        const d = source.detail || ({})
        return d.phase !== undefined ? d : d.focus || ({})
    }
    readonly property bool running: run.phase === "work" || run.phase === "break"
    readonly property bool resting: run.phase === "break"
    readonly property real total: (run.totalMin || run.workMin || 25) * 60000
    readonly property real leftMs: running ? Agenda.leftMs(run, clock) : total
    readonly property real progress: running ? Math.max(0, Math.min(1, 1 - leftMs / total)) : 0
    property real clock: Date.now()
    // the page's measures, from 岛仔's focus page scaled to this content area (ring 97 of 110, figures 40)
    readonly property real ringSize: Math.min(height, 97)
    readonly property int heroSize: Island.style.hero - 4
    readonly property int pillH: 31
    readonly property color pill: Island.style.button
    readonly property color solid: resting ? Theme.success : "#f23046" // the start button: 岛仔 theme.rs RED

    implicitWidth: 440
    implicitHeight: 110

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.running && root.run.endsAt > 0
        onTriggered: root.clock = Date.now()
    }
    // the agenda provider takes the focus actions on either of its cards
    function act(id) {
        if (root.hub)
            root.hub.activate(root.source.id || "agenda/today", id)
    }

    // ---- left: the ring -------------------------------------------------------------------------------------
    Item {
        id: ring
        objectName: "focusRing"
        width: root.ringSize
        height: root.ringSize
        x: Math.max(0, Math.round((left.width - width) / 2))
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: -3
        readonly property real stroke: 11
        readonly property real r: width / 2 - 4 - stroke / 2 // the arc's centre line, inside the halo
        Rectangle { // the halo: a thin faint ring of the phase's colour around the track
            anchors.fill: parent
            radius: width / 2
            color: "transparent"
            border.width: 5
            border.color: Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.2)
        }
        Rectangle { // the dark disc the glyph sits on
            anchors.centerIn: parent
            width: 2 * ring.r - ring.stroke; height: width
            radius: width / 2
            color: Qt.rgba(root.accent.r * 0.12, root.accent.g * 0.12, root.accent.b * 0.12, 1)
        }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath { // the track: the whole circle in the phase's colour, the arc brighter over it
                strokeColor: root.running ? Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.35) : root.accent
                strokeWidth: ring.stroke
                fillColor: "transparent"
                PathAngleArc {
                    centerX: ring.width / 2; centerY: ring.height / 2
                    radiusX: ring.r; radiusY: ring.r
                    startAngle: 0; sweepAngle: 360
                }
            }
            ShapePath {
                strokeColor: Qt.lighter(root.accent, 1.15)
                strokeWidth: ring.stroke
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                PathAngleArc {
                    centerX: ring.width / 2; centerY: ring.height / 2
                    radiusX: ring.r; radiusY: ring.r
                    startAngle: -90; sweepAngle: root.running ? 360 * Math.max(0.005, root.progress) : 0
                }
            }
        }
        Icon {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: 1
            name: "timer"
            size: Math.round(ring.width * 0.46)
            strokeWidth: 2.4
            color: "#ffffff"
        }
    }
    Item { id: left; width: Math.round(root.width * 0.3); height: parent.height }

    // ---- right: time, caption, capsules -----------------------------------------------------------------------
    Item {
        id: right
        x: left.width + Math.round(root.width * 0.03)
        width: root.width - x - 8
        height: parent.height

        Text {
            id: time
            objectName: "focusCountdown"
            anchors.horizontalCenter: parent.horizontalCenter
            y: 38 - baselineOffset // the digits stand on y 38, whatever the font's ascent
            width: Math.min(implicitWidth, parent.width - 2 * (reset.width + 8))
            horizontalAlignment: Text.AlignHCenter
            text: Agenda.mmss(root.leftMs)
            color: root.resting ? root.accent : "#ffffff"
            font.pixelSize: root.heroSize
            font.weight: Font.Bold
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
        Rectangle { // reset: ends the run, the timer is back at the full work length
            id: reset
            objectName: "focusReset"
            anchors.left: time.right
            anchors.leftMargin: 12
            y: time.y + time.baselineOffset - 28 // centred on the digits
            width: 27; height: 27; radius: 13.5
            color: resetTap.pressed ? "#3a3a3e" : resetHover.hovered ? "#323236" : Island.style.card
            Icon { anchors.centerIn: parent; name: "rotate-ccw"; size: 15; strokeWidth: 2.6; color: "#e6e6e6" }
            HoverHandler { id: resetHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { id: resetTap; onTapped: if (root.running) root.act("focus-stop") }
            Accessible.role: Accessible.Button
            Accessible.name: "重置"
        }
        Text {
            objectName: "focusPhase"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: time.baseline
            anchors.topMargin: 3
            height: 18
            lineHeightMode: Text.FixedHeight
            lineHeight: 18
            verticalAlignment: Text.AlignVCenter
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: root.resting ? "休息时间" : "专注时间"
            color: Island.style.dim
            font.pixelSize: Island.style.body
            elide: Text.ElideRight
        }

        Row { // 专注 · start / stop · 休息, centred under the time
            id: pills
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 6
            spacing: 12
            readonly property real side: Math.max(56, Math.min(109, (right.width - play.width - 2 * spacing) / 2))
            Capsule {
                objectName: "focusWork"
                width: pills.side
                label: "专注"
                tint: Theme.destructive
                selected: !root.resting
                onTapped: if (root.run.phase !== "work") root.act("focus-start")
            }
            Rectangle {
                id: play
                objectName: "focusStart"
                width: 45; height: root.pillH; radius: height / 2
                color: playTap.pressed ? Qt.darker(root.solid, 1.15) : playHover.hovered ? Qt.lighter(root.solid, 1.08) : root.solid
                Shape {
                    anchors.centerIn: parent
                    width: 24; height: 24
                    scale: 16 / 24
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        fillColor: "#ffffff"
                        strokeColor: "transparent"
                        PathSvg { path: root.running ? "M6 6h12v12H6z" : "M7 4.5v15a1 1 0 0 0 1.5.86l12.5-7.5a1 1 0 0 0 0-1.72L8.5 3.64A1 1 0 0 0 7 4.5z" }
                    }
                }
                HoverHandler { id: playHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { id: playTap; onTapped: root.act(root.running ? "focus-stop" : root.resting ? "focus-break" : "focus-start") }
                Accessible.role: Accessible.Button
                Accessible.name: root.running ? "结束" : "开始"
            }
            Capsule {
                objectName: "focusBreak"
                width: pills.side
                label: "休息"
                tint: Theme.success
                selected: root.resting
                onTapped: if (!root.resting) root.act("focus-break")
            }
        }
    }

    // a capsule: dark grey with a white label, tinted with its phase's colour while that phase is the one shown
    component Capsule: Rectangle {
        id: cap
        property string label
        property color tint
        property bool selected
        signal tapped()
        height: root.pillH
        radius: height / 2
        readonly property color base: selected ? Qt.tint(root.pill, Qt.rgba(tint.r, tint.g, tint.b, 0.24)) : root.pill
        color: capTap.pressed ? Qt.lighter(base, 1.25) : capHover.hovered ? Qt.lighter(base, 1.12) : base
        Text {
            anchors.centerIn: parent
            width: parent.width - 12
            horizontalAlignment: Text.AlignHCenter
            text: cap.label
            color: cap.selected ? Qt.tint("#ffffff", Qt.rgba(cap.tint.r, cap.tint.g, cap.tint.b, 0.5)) : "#ffffff"
            font.pixelSize: Island.style.body + 1
            font.weight: Font.Bold
            elide: Text.ElideRight
        }
        HoverHandler { id: capHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { id: capTap; onTapped: cap.tapped() }
        Accessible.role: Accessible.Button
        Accessible.name: label
    }
}
