// CardIcon: a card's `icon` on the black island: a picture (file:, qrc: album art) as a rounded image, a remote one
// (http:) as a plain image, "hx:face" as the island's mascot face (assets/face-128.png, round with alpha),
// "app:<name>" as an application's own icon from the icon theme (image://appicon, src/ui/app_icon_provider.h),
// "brand:<slug>" as HX-UI-Qt's mark of that product in its own colour (HxBrands, e.g. brand:telegram), else
// a Lucide glyph in `tint` (white by default). No background behind a glyph.
// `icon` may list fallbacks after "|" (Island.glyph adds the provider's glyph): the first one that can be drawn is
// used, so an app icon missing from the theme or a glyph name outside the bundled set falls back instead of drawing
// nothing. When none can be drawn, `drawable` is false and the icon takes no room.
//   CardIcon { icon: Island.glyph(card); size: 22; radius: 6 }
import QtQuick
import HxUi

Item {
    id: root
    property string icon: ""
    property int size: 20
    property real radius: size * 0.27
    property color tint: "#ffffff"
    property real glyphScale: 0.82
    readonly property var candidates: icon.split("|").filter(s => s !== "")
    // the app icon (first candidate) failed to load: move on to the next
    readonly property bool appFailed: appImage.status === Image.Error || appImage.status === Image.Null
    readonly property string chosen: {
        for (let i = 0; i < candidates.length; ++i) {
            const c = candidates[i]
            if (/^(file|qrc|https?):/.test(c) || c === "hx:face" || c === "hx:mic")
                return c
            if (c.startsWith("app:")) {
                if (i === 0 && !appFailed)
                    return c
                continue
            }
            if (c.startsWith("brand:")) {
                if (HxBrands.has(c.slice(6)))
                    return c
                continue
            }
            if (Icons.path(c) !== "")
                return c
        }
        return ""
    }
    readonly property bool local: /^(file|qrc):/.test(chosen)
    readonly property bool remote: /^https?:/.test(chosen)
    readonly property bool face: chosen === "hx:face"
    readonly property bool mic: chosen === "hx:mic"
    readonly property bool app: chosen.startsWith("app:")
    readonly property bool brand: chosen.startsWith("brand:")
    readonly property bool picture: local || remote || face || app || brand
    readonly property bool drawable: chosen !== ""
    implicitWidth: drawable ? size : 0
    implicitHeight: size

    Image { // decoded at the drawn size (2x screens), not the cover's own (src/ui/art_provider.h)
        visible: root.local
        anchors.fill: parent
        source: root.local ? "image://art/" + encodeURIComponent(root.chosen) + "?r=" + (root.radius / root.size) : ""
        sourceSize: Qt.size(root.size * 2, root.size * 2)
        smooth: true
    }
    Image {
        visible: root.remote
        anchors.fill: parent
        source: root.remote ? root.chosen : ""
        sourceSize: Qt.size(root.size * 2, root.size * 2)
        fillMode: Image.PreserveAspectCrop
    }
    Image { // tried whenever the first candidate is an app icon; shown only if it loaded
        id: appImage
        visible: root.app
        anchors.fill: parent
        source: root.candidates.length && root.candidates[0].startsWith("app:")
                ? "image://appicon/" + root.candidates[0].slice(4) : ""
        // fixed, not from `size`: callers size the icon by `picture` (ExpandedView), which follows this load, so a
        // size-derived sourceSize reloads the image and loops; 128 covers the largest icon (56 px) on 2x screens
        sourceSize: Qt.size(128, 128)
        asynchronous: false
        cache: true
        smooth: true
    }
    Loader { // the face only exists where it is shown
        active: root.face
        anchors.fill: parent
        sourceComponent: Image {
            source: "face.png"
            sourceSize: Qt.size(root.size * 2, root.size * 2) // 2x screens; the file is 128 px
            smooth: true
            mipmap: false
        }
    }
    Loader {
        active: root.brand
        anchors.centerIn: parent
        sourceComponent: BrandIcon { brand: root.chosen.slice(6); colored: true; size: Math.round(root.size * 0.86) }
    }
    Loader {
        active: root.mic
        anchors.centerIn: parent
        sourceComponent: MicGlyph { size: Math.round(root.size * root.glyphScale); color: root.tint }
    }
    Icon {
        visible: !root.picture && !root.mic && root.drawable
        anchors.centerIn: parent
        name: visible ? root.chosen : ""
        size: Math.round(root.size * root.glyphScale)
        color: root.tint
    }
}
