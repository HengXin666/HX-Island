// SetCard: 岛仔's settings card: fill rgb(35,35,38), radius 10, inner margin 16×12, rows 8 apart
// (daozai src/extras.rs:1714 settings_card).
//   SetCard { SetRow { ... }  SetSeparator {}  SetRow { ... } }
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: card
    default property alias rows: col.data
    property alias spacing: col.spacing
    Layout.fillWidth: true
    implicitHeight: col.implicitHeight + 24
    radius: 10
    color: SetPal.card
    ColumnLayout {
        id: col
        x: 16; y: 12
        width: card.width - 32
        spacing: 8
        opacity: !card.enabled && (!card.parent || card.parent.enabled) ? 0.45 : 1
    }
}
