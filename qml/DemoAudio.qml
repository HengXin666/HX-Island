// DemoAudio: a made-up song for the ambient light's preview in the settings window (AmbientLight reads it like
// AudioLevels): a 120 BPM four-on-the-floor kick, a snare on 2 and 4, hats on every eighth and a slow swell, 60 frames
// a second, only while `running`. Each kick is a beat (`beats`, `pulse`) and kicks the low bands up, the snare the
// mids, the hats the highs, so every style visibly hits on the drum. `t` can be set by hand for still frames
// (screenshots). request() is a no-op: it captures nothing.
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
    readonly property real beatPhase: (t * 2) % 1                       // 120 BPM: a kick every 0.5 s
    readonly property int beatIndex: Math.floor(t * 2)
    readonly property real kick: Math.exp(-beatPhase * 0.5 / 0.12)
    readonly property real snare: beatIndex % 2 ? Math.exp(-beatPhase * 0.5 / 0.09) : 0
    readonly property real hat: Math.exp(-((t * 4) % 1) * 0.25 / 0.04)
    readonly property real swell: 0.5 + 0.5 * Math.sin(t * 0.7)
    readonly property real accent: beatIndex % 4 === 0 ? 1 : 0.7           // the bar's downbeat hits hardest
    readonly property real pulse: accent * Math.exp(-beatPhase * 0.5 / 0.18) // as AudioLevels.pulse
    readonly property real level: Math.min(1, 0.3 + 0.2 * swell + 0.4 * kick)
    readonly property real bass: Math.min(1, 0.15 + 0.85 * kick * accent)
    readonly property int beats: beatIndex
    readonly property var fine: {
        const out = []
        for (let i = 0; i < bands; ++i) {
            const u = i / (bands - 1)
            const bed = 0.25 * (1 - 0.5 * u) * (0.7 + 0.3 * Math.sin(t * (1.7 + u * 2.3) + i * 1.3)) + 0.1 * swell
            const drums = (u < 0.2 ? 0.85 * kick * accent * (1 - u * 2)
                         : u < 0.55 ? 0.7 * snare * (0.6 + 0.4 * Math.sin(i * 2.1))
                         : 0.55 * hat * (0.5 + 0.5 * Math.sin(i * 3.7 + t)))
            out.push(Math.max(0, Math.min(1, bed + drums)))
        }
        return out
    }
    function request(viewer, on, source) {}
    property Timer clock: Timer {
        interval: 16
        repeat: true
        running: root.running
        onTriggered: root.t += 0.016
    }
}
