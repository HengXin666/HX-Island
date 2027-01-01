// SetSearchBox: the sidebar's 搜索设置 box: 160×28, radius 7, rgb(40,40,45) (hover 46,46,52; focused 52,52,58),
// a lens at x 15 (r 4.2), text at x 26, 12 px (daozai src/extras.rs:2565 settings_search_box).
import QtQuick
import QtQuick.Controls.Basic as C

Rectangle {
    id: box
    property alias text: input.text
    implicitWidth: 160; implicitHeight: 28
    radius: 7
    color: input.activeFocus ? SetPal.searchFocus : hov.hovered ? SetPal.searchHover : SetPal.searchFill
    Canvas {
        x: 15 - 6; y: box.height / 2 - 1 - 6; width: 14; height: 14
        property color ink: input.activeFocus ? SetPal.searchText : SetPal.searchHint
        onInkChanged: requestPaint()
        onPaint: {
            const g = getContext("2d"); g.reset(); g.strokeStyle = ink; g.lineWidth = 1.3
            g.beginPath(); g.arc(6, 6, 4.2, 0, Math.PI * 2); g.stroke()
            g.beginPath(); g.moveTo(9, 9); g.lineTo(12, 12); g.stroke()
        }
    }
    C.TextField {
        id: input
        x: 26; width: box.width - 26 - 26; height: box.height
        leftPadding: 2; rightPadding: 0; topPadding: 0; bottomPadding: 0
        verticalAlignment: TextInput.AlignVCenter
        color: SetPal.searchText
        font.pixelSize: 12
        placeholderText: "搜索设置"
        placeholderTextColor: SetPal.searchHint
        selectByMouse: true
        focusPolicy: Qt.StrongFocus
        activeFocusOnPress: true
        background: null
    }
    Item { // 清空搜索
        visible: input.text !== ""
        x: box.width - 14 - 12; y: box.height / 2 - 12; width: 24; height: 24
        Rectangle { anchors.centerIn: parent; width: 18; height: 18; radius: 9; color: SetPal.c("#48484f", "#e2e6ed"); visible: ch.hovered }
        SetText { anchors.centerIn: parent; px: 12; text: "×"; color: SetPal.c("#d5d5d5", "#404040") }
        HoverHandler { id: ch; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: { input.text = ""; input.forceActiveFocus() } }
    }
    HoverHandler { id: hov; cursorShape: Qt.IBeamCursor }
}
