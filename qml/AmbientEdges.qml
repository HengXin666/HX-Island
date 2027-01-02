// AmbientEdges: the music ambient light on the screen itself (#v1, #173), in one of three placements:
//   "edges" 屏幕边缘: four strips on the screen's edges (one light ring: the colours flow from the top edge clockwise)
//   "lower" 下半屏:   the lower half of the screen (the old "bottom" strip setting maps here)
//   "full"  全屏:     the whole screen
// Every surface is an EdgeLightWindow: a Wayland layer-shell surface on the Top layer, with an empty input region (clicks
// go through to the windows under it), no keyboard and no focus, redrawn at the display's refresh; none is mapped
// unless a song plays and the placement wants it, so an idle island has no extra surface. HX-UI-Qt styles (hx*) draw
// with AmbientViz (HX-UI-Qt's own visualisers on HX-UI-Qt's analyzer), the island's own styles with AmbientLight.
// Loaded by IslandSurface only while the placement wants it (the surfaces' type comes from the app, not from QML),
// and reads everything from that surface: `host`.
//   Loader { source: "AmbientEdges.qml"; onLoaded: item.host = surface }
pragma ComponentBehavior: Bound
import QtQuick
import HxIsland.Ambient

Item {
    id: root
    property var host: null // the IslandSurface
    readonly property string screenName: host ? host.ambientScreen : ""
    readonly property string placement: !host ? "edges" : host.ambientPlace === "bottom" ? "lower" : host.ambientPlace
    readonly property bool on: !!host && host.ambientOn
    readonly property var card: host ? host.glowCard : null
    readonly property var audio: host ? host.audio : null
    readonly property QtObject analyzer: audio && audio.analyzer ? audio.analyzer : null
    readonly property string style: !host ? "halo" : host.ambientStyle === "glow" ? "halo" : host.ambientStyle // the glow's halo image is the island's shape
    readonly property bool hx: style.indexOf("hx") === 0
    readonly property real intensity: host ? host.ambientIntensity : 0.7
    readonly property real sensitivity: host ? host.ambientSensitivity : 1
    readonly property var colors: host ? host.ambientColors : []
    readonly property int thickness: Math.round(96 * Math.max(0.6, Math.min(1.5, 0.5 + 0.5 * intensity)))
    readonly property bool wanted: on && !!card && screenName !== ""
                                   && (placement === "edges" || placement === "lower" || placement === "full")
    readonly property real sw: host ? Math.max(1, host.ambientScreenSize.width) : 1
    readonly property real sh: host ? Math.max(1, host.ambientScreenSize.height) : 1
    readonly property real perimeter: 2 * (sw + sh)

    Repeater {
        // surface, where it starts on the ring and how long it is
        model: !root.wanted ? [] : root.placement === "lower" ? [{ e: "lower", o: 0, s: 1 }]
             : root.placement === "full" ? [{ e: "full", o: 0, s: 1 }]
             : [{ e: "top", o: 0, s: root.sw }, { e: "right", o: root.sw, s: root.sh },
                { e: "bottom", o: root.sw + root.sh, s: root.sw }, { e: "left", o: 2 * root.sw + root.sh, s: root.sh }]
        Item {
            id: slot
            required property var modelData
            readonly property string e: modelData.e
            readonly property bool area: e === "lower" || e === "full"
            EdgeLightWindow {
                id: surface
                edge: slot.e
                thickness: root.thickness
                screenName: root.screenName
                shown: root.wanted
                // HX-UI-Qt's visualisers
                AmbientViz {
                    width: surface.width
                    height: surface.height
                    visible: root.hx
                    on: surface.shown && root.hx
                    audio: root.audio
                    analyzer: root.analyzer
                    card: root.card
                    style: root.style
                    edge: slot.area ? "area" : slot.e
                    intensity: root.intensity
                    sensitivity: root.sensitivity
                    colors: root.colors
                }
                // the island's own styles: a line along the bottom of an area, or along this strip's edge (its
                // inside is local +y: AmbientLight "line")
                AmbientLight {
                    width: surface.width
                    height: surface.height
                    visible: !root.hx
                    audio: root.audio
                    card: root.card
                    on: surface.shown && !root.hx
                    style: root.style
                    intensity: root.intensity
                    sensitivity: root.sensitivity
                    colors: root.colors
                    track: "line"
                    reach: slot.area ? height * 0.45 : root.thickness * 0.8
                    phaseOffset: slot.area ? 0 : slot.modelData.o / root.perimeter
                    phaseSpan: slot.area ? 1 : slot.modelData.s / root.perimeter
                    readonly property string lineEdge: slot.area ? "bottom" : slot.e
                    lineFrom: ({ top: Qt.point(0, 0), right: Qt.point(width, 0),
                                 bottom: Qt.point(width, height), left: Qt.point(0, height) })[lineEdge]
                    lineTo: ({ top: Qt.point(width, 0), right: Qt.point(width, height),
                               bottom: Qt.point(0, height), left: Qt.point(0, 0) })[lineEdge]
                    inward: ({ top: Qt.point(0, 1), right: Qt.point(-1, 0), bottom: Qt.point(0, -1), left: Qt.point(1, 0) })[lineEdge]
                }
            }
        }
    }
}
