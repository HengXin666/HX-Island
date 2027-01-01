# writes frame_strip.qml: the real DzOutline (qml/DzOutline.qml) drawn at every 3rd frame (50 ms) of each scenario,
# sized from a curves CSV (hx_curves.mjs output); content = a card faded by reveal (and slid/faded on a page turn)
import csv, json, sys
rows = {}
for r in csv.DictReader(open(sys.argv[1])):
    rows.setdefault(r["scenario"], []).append(r)
data = {sc: [{k: (float(v) if v not in ("", None) and k != "scenario" else None) for k, v in r.items() if k != "scenario"}
             for r in rs[::3][:16]] for sc, rs in rows.items()}
open(sys.argv[2], "w").write("""import QtQuick
import QtTest
import "../../qml"
Item {
    id: strip
    width: 16 * 150 + 90; height: 3 * 150 + 10
    readonly property var frames: %s
    Rectangle { anchors.fill: parent; color: "#e6e6ea" }
    Column {
        Repeater {
            model: ["open", "close", "page"]
            Row {
                id: row
                required property string modelData
                height: 150
                Text { width: 90; height: 150; text: row.modelData; verticalAlignment: Text.AlignVCenter; leftPadding: 8; font.pixelSize: 14 }
                Repeater {
                    model: strip.frames[row.modelData]
                    Item {
                        id: cell
                        required property var modelData
                        width: 150; height: 150
                        Item {
                            width: 440; height: 400; scale: 0.34; transformOrigin: Item.TopLeft
                            DzOutline {
                                id: o
                                anchors.fill: parent
                                shapeW: cell.modelData.w; shapeH: cell.modelData.h
                                shapeX: (440 - shapeW) / 2; shapeY: 0
                                restH: 30; pageH: row.modelData === "page" ? cell.modelData.h / Math.max(0.001, cell.modelData.p) : 232
                            }
                            Item { // the content, clipped to the panel like 岛仔
                                x: o.shapeX; width: o.shapeW; height: o.shapeH; clip: true
                                Rectangle { x: 38 + (cell.modelData.slide || 0); y: 50; width: 343; height: 150; radius: 14; color: "#3eacf8"
                                            opacity: cell.modelData.reveal * (cell.modelData.in_opacity === null ? 1 : cell.modelData.in_opacity) }
                                Text { x: 15; y: 12; text: "天气"; color: "white"; font.pixelSize: 29
                                       opacity: cell.modelData.reveal * (cell.modelData.header === null ? 1 : cell.modelData.header) }
                            }
                        }
                        Text { x: 4; y: 134; text: Math.round(cell.modelData.t * 1000) + " ms"; font.pixelSize: 11; color: "#444" }
                    }
                }
            }
        }
    }
    TestCase {
        name: "strip"; when: windowShown
        function test_grab() { wait(200); const img = grabImage(strip); img.save("%s") }
    }
}
""" % (json.dumps(data), sys.argv[3]))
