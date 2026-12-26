// IslandSurface: the island on one screen. collapsed pill (Hub.top) -> compact (hover, 2-3 cards) -> expanded
// (click, every card). The shell morphs width, height and radius with a spring curve; contents fade in with
// OpacityAnimator. Nothing runs while idle: Behaviors only fire on a state change.
//   IslandSurface { hub: Hub }   (C++ reads inputRect, wantLarge and expanded; see src/ui/surface_window.h)
import QtQuick
import HxUi

Item {
    id: root
    required property QtObject hub
    property string forcedState: "" // shots: collapsed | compact | expanded
    property int pad: 16            // shadow room around the shell, = ScreenManager::kPad
    property string mode: "collapsed"

    readonly property var topCard: hub ? hub.top : null
    readonly property bool hasTop: !!topCard && !!topCard.id
    readonly property string shown: forcedState !== "" ? forcedState : mode
    readonly property bool morphing: wAnim.running || hAnim.running
    readonly property bool expanded: shown === "expanded"
    readonly property bool wantLarge: shown !== "collapsed" || morphing
    readonly property rect inputRect: Qt.rect(shell.x, shell.y, shell.width, shell.height)

    readonly property int pillH: 38
    readonly property int pillW: Math.min(360, Math.max(hasTop ? 168 : 96, pill.implicitWidth + 28))
    readonly property int compactW: 400
    readonly property int expandedW: 440
    readonly property int maxH: 640

    implicitWidth: 480
    implicitHeight: 680

    function contentHeight(loader) {
        return loader.item ? Math.min(maxH, loader.item.implicitHeight + 2 * Theme.space3) : pillH
    }
    readonly property int targetW: shown === "expanded" ? expandedW : shown === "compact" ? compactW : pillW
    readonly property int targetH: shown === "expanded" ? contentHeight(expandedLoader)
                                 : shown === "compact" ? contentHeight(compactLoader) : pillH

    // contents fade in on the render thread once the state settles; reduced motion shows them at once
    OpacityAnimator { id: fader; from: 0; to: 1; duration: Theme.durBase }
    function fadeIn(item) {
        fader.stop()
        item.opacity = 1
        if (Theme.reducedMotion)
            return
        fader.target = item
        fader.start()
    }

    Timer {
        id: leaveTimer
        interval: 400 // collapse after the pointer left + 400 ms
        onTriggered: root.mode = "collapsed"
    }
    Timer {
        id: peekTimer
        interval: 5000
        onTriggered: if (!hover.hovered && root.mode === "compact") root.mode = "collapsed"
    }
    // urgency 2 opens the island by itself for a few seconds
    onTopCardChanged: {
        if (hasTop && topCard.urgency >= 2 && mode === "collapsed" && forcedState === "") {
            mode = "compact"
            peekTimer.restart()
        }
    }

    Item {
        id: shell
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.pad
        width: root.targetW
        height: root.targetH
        Behavior on width {
            NumberAnimation {
                id: wAnim
                duration: root.targetW > shell.width ? Theme.durSlow : Theme.durBase * 1.4
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.easeSpring
            }
        }
        Behavior on height {
            NumberAnimation {
                id: hAnim
                duration: root.targetH > shell.height ? Theme.durSlow : Theme.durBase * 1.4
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.easeSpring
            }
        }

        // one static 9-patch shadow: no shader, no per-frame effect pass
        BorderImage {
            anchors.fill: parent
            anchors.margins: -28
            source: "shadow.png"
            border { left: 40; top: 40; right: 40; bottom: 40 }
            opacity: Theme.dark ? 1 : 0.45
        }
        Rectangle {
            id: bg
            anchors.fill: parent
            radius: root.shown === "collapsed" ? height / 2 : 26
            Behavior on radius { NumberAnimation { duration: Theme.durBase; easing.type: Easing.BezierSpline; easing.bezierCurve: Theme.easeOut } }
            color: Qt.rgba(Theme.background.r, Theme.background.g, Theme.background.b, Theme.dark ? 0.9 : 0.94)
            border.width: 1
            border.color: Theme.border
        }

        HoverHandler {
            id: hover
            enabled: root.forcedState === ""
            onHoveredChanged: {
                if (hovered) {
                    leaveTimer.stop()
                    peekTimer.stop()
                    if (root.mode === "collapsed") root.mode = "compact"
                } else {
                    leaveTimer.restart()
                }
            }
        }
        // under the contents: a click opens the island only where no card button took it
        MouseArea {
            anchors.fill: parent
            enabled: root.forcedState === "" && root.mode !== "expanded"
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: root.mode = "expanded"
        }

        Item {
            anchors.fill: parent
            clip: root.morphing // only while the shell is smaller than its content

            PillContent {
                id: pill
                anchors.centerIn: parent
                width: Math.min(implicitWidth, shell.width - 28)
                hub: root.hub
                card: root.topCard
                visible: root.shown === "collapsed"
                onVisibleChanged: if (visible) root.fadeIn(pill)
            }
            Loader {
                id: compactLoader
                anchors.top: parent.top
                anchors.topMargin: Theme.space3
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.compactW - 2 * Theme.space3
                active: root.shown === "compact"
                sourceComponent: CompactContent { hub: root.hub }
                onLoaded: root.fadeIn(compactLoader)
            }
            Loader {
                id: expandedLoader
                anchors.top: parent.top
                anchors.topMargin: Theme.space3
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.expandedW - 2 * Theme.space3
                height: root.contentHeight(expandedLoader) - 2 * Theme.space3
                active: root.shown === "expanded" // lazy: the full list exists only while open
                sourceComponent: ExpandedContent {
                    hub: root.hub
                    onCollapseRequested: root.mode = "compact"
                }
                onLoaded: root.fadeIn(expandedLoader)
            }
        }
    }
}
