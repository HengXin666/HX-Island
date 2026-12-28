// AudioBars: a playing song's bars, each the real level of one frequency band of what comes out of the speakers
// (AudioLevels, PipeWire). Asks for levels only while the song plays and the bars are on screen; draws nothing when
// there are none (no PipeWire, the stream not up yet), still dots while the output is silent. No easing: the levels
// already follow an envelope (Spectrum: 100 ms up, 500 ms down), so each frame is drawn once and nothing animates
// between them.
//   AudioBars { audio: audioLevels; source: card.id; playing: card.active; shown: compact.visible; maxHeight: 15 }
import QtQuick
import HxUi

Item {
    id: root
    property QtObject audio: null
    property string source: "" // the song's card id: the bars listen to the output that player plays to
    property bool playing: false
    property bool shown: true
    property int barWidth: 3
    property int maxHeight: 15
    property color color: Theme.brand
    // a hidden island (a fullscreen window on its screen) listens to nothing
    readonly property bool wanted: playing && shown && !!audio && (!Window.window || Window.window.visible)
    readonly property var levels: audio ? audio.bands : []
    readonly property int count: levels.length
    readonly property int gap: Math.max(2, Math.round(barWidth * 0.8))
    visible: wanted && audio.available
    implicitWidth: visible ? count * barWidth + Math.max(0, count - 1) * gap : 0
    implicitHeight: maxHeight

    onWantedChanged: if (audio) audio.request(root, wanted, source)
    onSourceChanged: if (wanted) audio.request(root, true, source)
    Component.onCompleted: if (wanted) audio.request(root, true, source)
    Component.onDestruction: if (audio) audio.request(root, false)

    Row {
        anchors.verticalCenter: parent.verticalCenter
        spacing: root.gap
        Repeater {
            model: root.count
            Rectangle {
                required property int index
                anchors.verticalCenter: parent.verticalCenter
                width: root.barWidth
                height: Math.max(root.barWidth, root.maxHeight * root.levels[index])
                radius: width / 2
                color: root.color
            }
        }
    }
}
