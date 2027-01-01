// DemoAudio: a made-up song for the ambient light's preview in the settings window (AmbientLight reads it like
// AudioLevels): a 120 BPM kick, a slow swell and a moving spectrum, 30 frames a second, only while `running`.
// `t` can be set by hand for still frames (screenshots). request() is a no-op: it captures nothing.
//   DemoAudio { id: demo; running: preview.visible }  AmbientLight { audio: demo; card: demo.card }
import QtQuick

QtObject {
    id: root
    property bool running: false
    property real t: 0
    readonly property var card: ({ id: "demo" })
    readonly property bool available: true
    readonly property bool audible: true
    readonly property int bands: 32
    readonly property real beatPhase: (t * 2) % 1                       // 120 BPM
    readonly property real kick: Math.exp(-beatPhase * 7)
    readonly property real swell: 0.5 + 0.5 * Math.sin(t * 0.7)
    readonly property real level: Math.min(1, 0.35 + 0.25 * swell + 0.3 * kick)
    readonly property real bass: Math.min(1, 0.2 + 0.75 * kick)
    readonly property int beats: Math.floor(t * 2)
    readonly property var fine: {
        const out = []
        for (let i = 0; i < bands; ++i) {
            const u = i / (bands - 1)
            const body = 0.55 * (1 - u * 0.6) * (0.6 + 0.4 * Math.sin(t * (2.1 + u * 3) + i * 0.9))
            out.push(Math.max(0, Math.min(1, body + (u < 0.2 ? 0.45 * kick : 0) + 0.15 * swell * Math.sin(u * 9 + t))))
        }
        return out
    }
    function request(viewer, on, source) {}
    property Timer clock: Timer {
        interval: 33
        repeat: true
        running: root.running
        onTriggered: root.t += 0.033
    }
}
