// ShotStage: screenshot script for --screenshot-all. A stand-in desktop top (a 50 px panel) with the island under
// it and, for the reminder shot, the drop-down card. The C++ Shooter drives shotList / prepareShot / finishShot.
import QtQuick
import HxUi

Rectangle {
    id: stage
    required property QtObject hub
    property int panel: 50
    property int gap: 6
    property string state_: "collapsed"
    property bool reminder: false
    width: 960
    height: 180
    color: Theme.muted

    // the top panel the island sits under (stand-in for Plasma's)
    Rectangle {
        width: parent.width
        height: stage.panel
        color: Theme.card
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: Theme.space5
            text: "00:32"
            color: Theme.mutedForeground
            font.pixelSize: Theme.fontBody
        }
    }

    IslandSurface {
        id: island
        anchors.horizontalCenter: parent.horizontalCenter
        y: stage.panel + stage.gap - pad
        hub: stage.hub
        forcedState: stage.state_
    }

    QtObject {
        id: shotController
        property var card: stage.hub ? stage.hub.top : ({})
        property bool leaving: false
        function act(id) {}
    }
    Loader {
        active: stage.reminder
        anchors.horizontalCenter: parent.horizontalCenter
        y: stage.panel + stage.gap - 16 + 38 + Theme.space3
        sourceComponent: ReminderSurface { controller: shotController }
    }

    readonly property var shots: [
        { scene: "media", state: "collapsed", h: 150, name: "collapsed-media" },
        { scene: "media", state: "compact", h: 560, name: "compact" },
        { scene: "media", state: "expanded", h: 760, name: "expanded" },
        { scene: "voice", state: "collapsed", h: 150, name: "voice-recording" },
        { scene: "voice", state: "compact", h: 600, name: "voice-compact" },
        { scene: "speed", state: "collapsed", h: 150, name: "collapsed-speed" },
        { scene: "approval", state: "expanded", h: 640, name: "approval" },
        { scene: "reminder", state: "collapsed", h: 420, name: "reminder-overlay", reminder: true },
        { scene: "backup", state: "compact", h: 360, name: "backup-progress" }
    ]

    function shotList() {
        const out = []
        for (const theme of ["dark", "light"])
            shots.forEach((s, i) => out.push(Object.assign({}, s, {
                theme: theme, file: theme + "-" + String(i + 1).padStart(2, "0") + "-" + s.name })))
        return out
    }
    function prepareShot(shot) {
        Theme.mode = shot.theme
        if (hub.setScene)
            hub.setScene(shot.scene)
        state_ = shot.state
        reminder = !!shot.reminder
        height = shot.h
    }
    function finishShot(shot) {
        reminder = false
    }
}
