// IslandText: a line of text on the island in one of its type roles (HX-Home docs/island-design-vs-daozai.md), bound
// to the width it is given: one line that elides by default, or up to `maxLines` wrapped lines, the last elided.
// In a Layout it fills the width and may shrink to nothing, so a long title never pushes its row past the island.
//   hero 28 / stat 22 (DemiBold, tabular figures), title 15 DemiBold, strong 12 DemiBold, body 12 at 85 %,
//   meta 11 at 55 %
//   IslandText { role: "title"; text: card.title }
//   IslandText { role: "body"; text: card.body; maxLines: 3 }
import QtQuick
import QtQuick.Layouts
import HxUi

Text {
    id: root
    property string role: "body"
    property int maxLines: 1
    readonly property bool figure: role === "hero" || role === "stat"
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    color: role === "meta" ? Qt.rgba(1, 1, 1, 0.55) : role === "body" ? Qt.rgba(1, 1, 1, 0.85) : "#ffffff"
    font.pixelSize: role === "hero" ? Theme.fontDisplay : role === "stat" ? Theme.fontStat
                  : role === "title" ? Theme.fontLarge : role === "meta" ? Theme.fontCaption : Theme.fontSmall
    font.weight: role === "body" || role === "meta" ? Font.Normal : Font.DemiBold
    font.features: figure ? { "tnum": 1 } : {}
    elide: Text.ElideRight
    wrapMode: maxLines > 1 ? Text.WrapAtWordBoundaryOrAnywhere : Text.NoWrap
    maximumLineCount: Math.max(1, maxLines)
    textFormat: Text.PlainText
}
