// LiveProgress: media progress that advances by itself from position + rate + updatedAt. One XAnimator per play run
// (render thread under the threaded loop, no JS per frame); stops while paused or hidden.
//   LiveProgress { position: card.positionMs; duration: card.durationMs; rate: card.rate; updatedAt: card.positionAt;
//                  playing: card.active; progress: card.progress }
// White on the island: `color` fill, `trackColor` the rest
import QtQuick
import HxUi

Item {
    id: root
    property real progress: 0   // used when duration is unknown
    property real position: 0   // ms at updatedAt (islandcore: positionMs at positionAt)
    property real duration: 0   // ms
    property real rate: 1
    property real updatedAt: 0  // ms since epoch
    property bool playing: false
    property color color: "#ffffff"
    property color trackColor: Qt.rgba(1, 1, 1, 0.22)
    implicitWidth: 200
    implicitHeight: 4

    function fraction() {
        if (!(duration > 0))
            return Math.max(0, Math.min(1, progress))
        const p = position + (playing && updatedAt > 0 ? (Date.now() - updatedAt) * rate : 0)
        return Math.max(0, Math.min(1, p / duration))
    }
    function restart() {
        anim.stop()
        const f = fraction()
        fill.x = -(1 - f) * track.width
        if (playing && visible && duration > 0 && rate > 0 && track.width > 0 && !Theme.reducedMotion && f < 1) {
            anim.from = fill.x
            anim.duration = (1 - f) * duration / rate
            anim.start()
        }
    }
    onPlayingChanged: restart()
    onPositionChanged: restart()
    onDurationChanged: restart()
    onProgressChanged: restart()
    onVisibleChanged: restart()
    onWidthChanged: restart()
    Component.onCompleted: restart()

    Rectangle {
        id: track
        anchors.fill: parent
        radius: height / 2
        color: root.trackColor
        clip: true
        Rectangle {
            id: fill
            width: track.width
            height: track.height
            radius: height / 2
            color: root.color
        }
        XAnimator {
            id: anim
            target: fill
            to: 0
        }
    }
}
