// QuotaResident: the AI quota card as a resident item of the compact pill, as 岛仔's: one ring per service in its
// colour with its mark inside, the ring showing what is left of the window nearest its limit (warning colour once past
// alertPct, full track for a balance). At most `count` services, the ones nearest their limits first.
//   QuotaResident { card: quotaCard; size: 28 }
import QtQuick

Row {
    id: root
    property var card: null
    property int size: 28
    property int count: 3
    readonly property var services: {
        const all = (card && card.items ? card.items : []).filter(s => (s.windows || []).length > 0 || !!s.balance)
        const used = s => Math.max(-1, ...(s.windows || []).filter(w => w.used >= 0 && !w.reset).map(w => w.used))
        return all.slice().sort((a, b) => used(b) - used(a)).slice(0, count)
    }
    spacing: Math.round(size * 0.22)

    Repeater {
        model: root.services
        QuotaMark {
            required property var modelData
            objectName: "quotaResident"
            service: modelData
            size: root.size
        }
    }
}
