// SetTime: a time of day typed as HH:MM, kept in config as minutes after midnight (asMinutes) or as "HH:MM".
// Written on Enter / focus out when it parses; a bad entry is marked and not written.
//   SetTime { minutes: s.val("providers.agenda.nap_from", 720); onCommitted: m => s.put("providers.agenda.nap_from", m) }
import QtQuick
import HxUi

TextField {
    id: root
    property int minutes: 0
    signal committed(int minutes)
    size: "sm"
    implicitWidth: 76
    horizontalAlignment: TextInput.AlignHCenter
    inputMethodHints: Qt.ImhPreferNumbers
    function fmt(m) { const h = Math.floor(m / 60), mm = m % 60; return (h < 10 ? "0" : "") + h + ":" + (mm < 10 ? "0" : "") + mm }
    function parse(t) {
        const m = /^\s*(\d{1,2})\s*[:：]\s*(\d{2})\s*$/.exec(t)
        if (!m || +m[1] > 24 || +m[2] > 59 || (+m[1] === 24 && +m[2] > 0)) return -1
        return Math.min(1439, +m[1] * 60 + +m[2])
    }
    text: fmt(minutes)
    error: parse(text) < 0
    onEditingFinished: { const m = parse(text); if (m >= 0 && m !== minutes) root.committed(m); else if (m < 0) text = fmt(minutes) }
}
