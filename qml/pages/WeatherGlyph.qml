// WeatherGlyph: the weather as 岛仔 draws it, filled and in colour: a white cloud (a grey one behind it when it is
// overcast), a yellow sun, a pale moon, blue rain, white snow, a yellow bolt, grey bands of fog. `name` is the
// weather provider's icon (sun, moon, cloud-sun, cloud-moon, cloud, cloud-fog, cloud-drizzle, cloud-rain,
// cloud-snow, cloud-lightning), or droplet for humidity. Every part is a path in a 24 grid, placed and scaled to `size`.
//   WeatherGlyph { name: day.icon; size: 18 }
import QtQuick
import QtQuick.Shapes

Item {
    id: root
    property string name: "cloud"
    property int size: 24
    readonly property real k: size / 24
    readonly property bool alone: name === "sun" || name === "moon" // the body fills the grid
    readonly property bool cloud: name.startsWith("cloud") && name !== "cloud-fog"
    readonly property bool below: ["cloud-rain", "cloud-drizzle", "cloud-snow", "cloud-lightning"].indexOf(name) >= 0
    readonly property string cloudPath: "M17.5 19H9a7 7 0 1 1 6.71-9h1.79a4.5 4.5 0 1 1 0 9Z" // Lucide's cloud
    readonly property color sunInk: "#ffc93c"
    implicitWidth: size
    implicitHeight: size

    // one part: a path in the 24 grid at (gx, gy), scaled by gs
    component Part: Shape {
        property real gx: 0
        property real gy: 0
        property real gs: 1
        x: gx * root.k; y: gy * root.k
        width: 24; height: 24
        scale: root.k * gs
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
    }
    component Fill: ShapePath { strokeColor: "transparent"; strokeWidth: 0 }
    component Stroke: ShapePath { fillColor: "transparent"; capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin }

    Part { // the sun: whole when alone, small behind the cloud's shoulder
        visible: root.name === "sun" || root.name === "cloud-sun"
        gx: root.alone ? 0 : 9.5; gy: root.alone ? 0 : -1; gs: root.alone ? 1 : 0.6
        Fill { fillColor: root.sunInk; PathSvg { path: "M12 7a5 5 0 1 0 0.001 0Z" } }
        Stroke {
            strokeColor: root.sunInk; strokeWidth: 2.2
            PathSvg { path: "M12 1.3v3 M12 19.7v3 M1.3 12h3 M19.7 12h3 M4.4 4.4l2.1 2.1 M17.5 17.5l2.1 2.1 M4.4 19.6l2.1-2.1 M17.5 6.5l2.1-2.1" }
        }
    }
    Part { // the moon
        visible: root.name === "moon" || root.name === "cloud-moon"
        gx: root.alone ? 0 : 10; gy: root.alone ? 0 : -1; gs: root.alone ? 1 : 0.55
        Fill { fillColor: "#f4e7b0"; PathSvg { path: "M12 3a6 6 0 0 0 9 9 9 9 0 1 1-9-9Z" } }
    }
    Part { // overcast: a grey cloud behind the white one
        visible: root.name === "cloud"
        gx: 5; gy: -4; gs: 0.7
        Fill { fillColor: "#8e8e98"; PathSvg { path: root.cloudPath } }
    }
    Part {
        visible: root.cloud
        gx: root.below ? 1.5 : 0; gy: root.below ? -3 : root.name === "cloud" ? 0 : 1; gs: root.below ? 0.88 : 1
        Fill { fillColor: root.below ? "#e6e8ee" : "#ffffff"; PathSvg { path: root.cloudPath } }
    }
    Part { // rain, drizzle
        visible: root.name === "cloud-rain" || root.name === "cloud-drizzle"
        Stroke {
            strokeColor: "#4ba3f7"; strokeWidth: 1.9
            PathSvg { path: root.name === "cloud-rain" ? "M9 17.6l-1 3.6 M13 17.6l-1 3.6 M17 17.6l-1 3.6" : "M10.5 18l-0.7 2.4 M15 18l-0.7 2.4" }
        }
    }
    Part { // snow
        visible: root.name === "cloud-snow"
        Fill { fillColor: "#ffffff"; PathSvg { path: "M8.5 18.2a1.35 1.35 0 1 0 .001 0Z M13 20.4a1.35 1.35 0 1 0 .001 0Z M17.5 18.2a1.35 1.35 0 1 0 .001 0Z" } }
    }
    Part { // a bolt
        visible: root.name === "cloud-lightning"
        Fill { fillColor: root.sunInk; PathSvg { path: "M12.5 14 L8.5 19.5 H11.5 L10.5 24 L15.5 17.5 H12.5 L13.5 14 Z" } }
    }
    Part { // a drop (the humidity tile)
        visible: root.name === "droplet"
        Fill { fillColor: "#4ba3f7"; PathSvg { path: "M12 22a7 7 0 0 0 7-7c0-2-1-3.9-3-5.5s-3.5-4-4-6.5c-.5 2.5-2 4.9-4 6.5C6 11.1 5 13 5 15a7 7 0 0 0 7 7z" } }
    }
    Part { // fog
        visible: root.name === "cloud-fog"
        Stroke { strokeColor: "#d1d1d6"; strokeWidth: 2.4; PathSvg { path: "M4 7h16 M6.5 12.5h11 M4 18h16" } }
    }
}
