// AmbientEdges: the music ambient light on the screen itself (#v1): four layer-shell strips on the screen's edges
// (placement "edges", one light ring: the colours flow from the top edge clockwise) or one strip along the bottom
// (placement "bottom"). Each strip is an EdgeLightWindow (Wayland layer-shell, input-transparent, no focus); none is
// mapped unless a song plays and the placement wants it, so an idle island has no extra surface.
// Loaded by IslandSurface only while the placement wants it (the strips' type comes from the app, not from QML), and
// reads everything from that surface: `host`.
//   Loader { source: "AmbientEdges.qml"; onLoaded: item.host = surface }
pragma ComponentBehavior: Bound
import QtQuick
import HxIsland.Ambient

Item {
    id: root
    property var host: null // the IslandSurface
    readonly property string screenName: host ? host.ambientScreen : ""
    readonly property string placement: host ? host.ambientPlace : "edges" // edges | bottom
    readonly property bool on: !!host && host.ambientOn
    readonly property var card: host ? host.glowCard : null
    readonly property var audio: host ? host.audio : null
    readonly property string style: !host ? "halo" : host.ambientStyle === "glow" ? "halo" : host.ambientStyle // the glow's halo image is the island's shape
    readonly property real intensity: host ? host.ambientIntensity : 0.7
    readonly property var colors: host ? host.ambientColors : []
    property int thickness: 72
    readonly property bool wanted: on && !!card && screenName !== "" && (placement === "edges" || placement === "bottom")
    readonly property real sw: host ? Math.max(1, host.ambientScreenSize.width) : 1
    readonly property real sh: host ? Math.max(1, host.ambientScreenSize.height) : 1
    readonly property real perimeter: 2 * (sw + sh)

    Repeater {
        // edge, where it starts on the ring and how long it is
        model: !root.wanted ? [] : root.placement === "bottom" ? [{ e: "bottom", o: 0, s: 1 }]
             : [{ e: "top", o: 0, s: root.sw }, { e: "right", o: root.sw, s: root.sh },
                { e: "bottom", o: root.sw + root.sh, s: root.sw }, { e: "left", o: 2 * root.sw + root.sh, s: root.sh }]
        Item {
            id: slot
            required property var modelData
            EdgeLightWindow {
                id: strip
                edge: slot.modelData.e
                thickness: root.thickness
                screenName: root.screenName
                shown: root.wanted
                readonly property real len: edge === "top" || edge === "bottom" ? root.sw : root.sh
                // each strip's line on its screen edge, drawn so its inside is local +y (AmbientLight "line")
                AmbientLight {
                    width: strip.width
                    height: strip.height
                    audio: root.audio
                    card: root.card
                    on: strip.shown
                    style: root.style
                    intensity: root.intensity
                    colors: root.colors
                    track: "line"
                    reach: root.thickness * 0.8
                    phaseOffset: root.placement === "bottom" ? 0 : slot.modelData.o / root.perimeter
                    phaseSpan: root.placement === "bottom" ? 1 : slot.modelData.s / root.perimeter
                    lineFrom: ({ top: Qt.point(0, 0), right: Qt.point(width, 0),
                                 bottom: Qt.point(width, height), left: Qt.point(0, height) })[strip.edge]
                    lineTo: ({ top: Qt.point(width, 0), right: Qt.point(width, height),
                               bottom: Qt.point(0, height), left: Qt.point(0, 0) })[strip.edge]
                    inward: ({ top: Qt.point(0, 1), right: Qt.point(-1, 0), bottom: Qt.point(0, -1), left: Qt.point(1, 0) })[strip.edge]
                }
            }
        }
    }
}
