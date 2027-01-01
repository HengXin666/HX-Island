// SetText: a settings label in 岛仔's sizes. `px` may be a half pixel (11.5, 12.5): it goes through pointSize
// (px × 0.75 at 96 dpi), QML pixelSize takes whole pixels only.
//   SetText { px: 13; text: "时间"; color: SetPal.text }
import QtQuick

Text {
    property real px: 12.5
    color: SetPal.text
    font.pointSize: px * 0.75
    elide: wrapMode === Text.NoWrap ? Text.ElideRight : Text.ElideNone
    maximumLineCount: wrapMode === Text.NoWrap ? 1 : 4
    textFormat: Text.PlainText
    opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
}
