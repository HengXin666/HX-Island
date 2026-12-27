// VoiceLevel: the dictation's speaking indicator. The level is already smoothed and gated in C++ (SpeechMeter), so
// the bars only scale one fixed waveform shape: tall in the middle, still dots while silent, never reshuffled.
//   VoiceLevel { level: card.level; bars: 9; barWidth: 2; maxHeight: 16 }
import QtQuick
import HxUi

LevelBars {
    id: root
    // a fixed, slightly uneven bell: reads as a voice, not as a meter
    readonly property var shape: {
        const a = []
        for (let i = 0; i < bars; ++i) {
            const bell = 1 - Math.abs(i - (bars - 1) / 2) / ((bars + 1) / 2)
            a.push(0.25 + 0.75 * bell * (0.8 + 0.2 * Math.abs(Math.sin((i + 1) * 2.3))))
        }
        return a
    }
    readonly property bool speaking: level > 0
    active: speaking
    values: speaking ? shape.map(v => v * level) : []
    color: "#ff5a5a"
}
