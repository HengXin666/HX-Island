// TrayIcon: one tray item in the drawer: its icon (image://tray, or a brand mark / glyph in fixtures; an item with
// no icon that draws gets its name's initial in a circle), dimmed while Passive, an accent dot while NeedsAttention,
// a soft white disc under the pointer, and its name (and the app it belongs to) in a plain-text tooltip on hover (an
// app's tooltip markup is never rendered) and as its accessible name, and the name itself in a small line under the
// icon so an initial-only item still says which app it is (#119 item 11). Emits clicks in global pixels.
//   TrayIcon { onActivated: (x, y) => tray.activate(key, x, y) }   (delegate of a TrayModel)
import QtQuick
import HxUi

Item {
    id: root
    objectName: "trayIcon"
    required property string key
    required property string title
    required property string name
    required property string tooltip
    required property string iconSource
    required property string look
    required property string initial
    required property bool attention
    required property bool passive
    property bool forceHover: false // screenshots: drawn hovered without a pointer
    readonly property bool hovered: hover.hovered || forceHover
    Accessible.role: Accessible.Button
    Accessible.name: name
    Accessible.description: tooltip
    signal activated(int x, int y)
    signal secondary(int x, int y)
    signal context(real sceneX, real sceneY) // the pointer in window (scene) coordinates
    signal scrolled(int delta, string orientation)

    function globalCenter() {
        const p = mapToGlobal(width / 2, height / 2)
        return { x: Math.round(p.x), y: Math.round(p.y) }
    }

    Rectangle {
        anchors.centerIn: glyph
        width: 38; height: 38; radius: 19
        color: Qt.rgba(1, 1, 1, tap.pressed ? 0.2 : 0.12)
        visible: root.hovered || tap.pressed
    }
    Item {
        id: glyph
        anchors.horizontalCenter: parent.horizontalCenter
        y: 8
        width: 22; height: 22
        opacity: root.passive ? 0.45 : 1
        Image {
            visible: root.iconSource !== ""
            anchors.fill: parent
            source: root.iconSource
            sourceSize: Qt.size(44, 44) // device px of a 22 px icon on a 2x screen (TrayIconProvider)
            fillMode: Image.PreserveAspectFit // a wide pixmap keeps its shape
            asynchronous: false
            smooth: true
        }
        BrandIcon {
            visible: root.iconSource === "" && root.look.startsWith("brand:")
            anchors.centerIn: parent
            brand: root.look.startsWith("brand:") ? root.look.slice(6) : ""
            size: 20
            colored: true
        }
        Icon {
            visible: root.iconSource === "" && root.look.startsWith("glyph:")
            anchors.centerIn: parent
            name: root.look.slice(6)
            size: 20
            color: "#ffffff"
        }
        Rectangle { // no icon of its own draws: its initial, never a placeholder glyph
            objectName: "trayInitial"
            visible: root.iconSource === "" && root.look === ""
            anchors.centerIn: parent
            width: 22; height: 22; radius: 11
            color: Qt.rgba(1, 1, 1, 0.16)
            Text {
                anchors.centerIn: parent
                text: root.initial
                textFormat: Text.PlainText
                color: "#ffffff"
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
        }
    }
    Rectangle {
        visible: root.attention
        anchors.left: glyph.right
        anchors.bottom: glyph.top
        anchors.margins: -3
        width: 6; height: 6; radius: 3
        color: Theme.brand
    }
    Text { // the item's name: an initial or a generic glyph alone does not say which app it is
        objectName: "trayLabel"
        anchors.top: glyph.bottom
        anchors.topMargin: 6
        x: 2; width: parent.width - 4
        horizontalAlignment: Text.AlignHCenter
        text: root.name !== "" ? root.name : root.title
        textFormat: Text.PlainText
        elide: Text.ElideRight
        color: Qt.rgba(1, 1, 1, root.passive ? 0.4 : 0.66)
        font.pixelSize: 10.5
    }
    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    Tooltip {
        id: tip
        objectName: "trayTooltip"
        text: root.tooltip
        shown: root.hovered && !tap.pressed
        // a long title or status line wraps inside 300 px and stops after 6 lines, so the tip never runs off the
        // island's surface (the overlay keeps it inside the window's margins)
        width: Math.min(implicitWidth, 300)
        contentItem: Text { // plain: an app's tooltip is shown as written, never parsed as markup
            text: tip.text
            textFormat: Text.PlainText
            font: tip.font
            color: Theme.popoverForeground
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            maximumLineCount: 6
            elide: Text.ElideRight
        }
    }
    TapHandler {
        id: tap
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
        onTapped: (point, button) => {
            const g = root.globalCenter()
            if (button === Qt.RightButton) {
                const s = root.mapToItem(null, point.position.x, point.position.y)
                root.context(s.x, s.y)
            }
            else if (button === Qt.MiddleButton)
                root.secondary(g.x, g.y)
            else
                root.activated(g.x, g.y)
        }
    }
    WheelHandler {
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => {
            const horizontal = Math.abs(event.angleDelta.x) > Math.abs(event.angleDelta.y)
            root.scrolled(horizontal ? event.angleDelta.x : event.angleDelta.y, horizontal ? "horizontal" : "vertical")
            event.accepted = true
        }
    }
}
