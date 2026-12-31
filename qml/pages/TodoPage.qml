// TodoPage: 岛仔's 待办清单 page 1:1 (daozai src/pages.rs:1334-1606, ref/todo.png; BASELINE §2.5). Left: done/total
// in HERO bold (done GREEN when all done) with "/n" 16 GRAY, 已完成, a 41-wide GREEN bar, 加一个 / 改一下 capsules.
// Right: the list card TODO_LIST_RECT (122,31)-(377,124) with the compose field + 添加, rows of check ring, title, ×,
// and 共 n 项 · 滚轮查看. Data: the agenda card's todo items (card.detail.items kind "todo"), actions done:<id>.
//   TodoPage { card: agendaCard; hub: Hub }   (page width 419, height 140)
import QtQuick
import QtQuick.Controls.Basic as C
import HxUi

Item {
    id: root
    objectName: "todoPage"
    property var card
    property QtObject hub
    readonly property string pageTitle: "待办"
    readonly property string pageTitleAccent: "清单"
    readonly property color pageTitleAccentColor: gREEN
    readonly property var headerActions: []

    readonly property color gREEN: Qt.rgb(48/255, 209/255, 88/255)       // daozai src/theme.rs GREEN
    readonly property color gRAY: Qt.rgb(178/255, 178/255, 186/255)      // daozai src/theme.rs:27 GRAY
    readonly property color bTN: Qt.rgb(40/255, 40/255, 43/255)          // daozai src/theme.rs:29 BTN
    readonly property color cARD: Qt.rgb(22/255, 22/255, 24/255)         // daozai src/theme.rs CARD
    readonly property color dIM: Qt.rgb(110/255, 110/255, 118/255)       // daozai src/theme.rs DIM
    readonly property real hERO: 29                                      // daozai src/theme.rs:66
    readonly property real bODY: 11.5                                    // daozai src/theme.rs:67
    readonly property real sMALL: 11                                     // daozai src/theme.rs:68
    readonly property real u: width / 419
    function P(v) { return v * u }

    readonly property var detail: (card && card.detail) || ({})
    readonly property var todos: (detail.items || []).filter(r => r.kind === "todo")
    readonly property int done: todos.filter(r => r.done).length
    readonly property int total: todos.length
    property int first: 0
    readonly property var shown: todos.slice(first, first + 4)

    implicitWidth: 419
    implicitHeight: 140 * u
    function act(id) { if (root.hub && id) root.hub.activate(root.card.id, id) }

    // ---- left: the count ----
    Row {
        x: root.P(42); y: root.P(75) - root.P(root.hERO)
        Text { text: root.done; color: root.total > 0 && root.done === root.total ? root.gREEN : "#ffffff"
            font.pixelSize: root.P(root.hERO); font.weight: Font.Bold; font.features: { "tnum": 1 } }
        Text { anchors.baseline: parent.children[0].baseline; text: "/" + root.total; color: root.gRAY
            font.pixelSize: root.P(16); font.features: { "tnum": 1 } }
    }
    Text { x: root.P(43); y: root.P(89) - root.P(11); text: "已完成"; color: root.gRAY; font.pixelSize: root.P(root.sMALL) }
    Rectangle { x: root.P(43); y: root.P(96); width: root.P(41); height: root.P(3); radius: height / 2; color: Qt.rgb(34/255, 34/255, 37/255)
        Rectangle { width: root.total > 0 ? parent.width * root.done / root.total : 0; height: parent.height; radius: parent.radius; color: root.gREEN } }
    Repeater {
        model: [{ x: 42, w: 36, t: "加一个" }, { x: 81, w: 36, t: "改一下" }]
        Rectangle {
            required property var modelData
            x: root.P(modelData.x); y: root.P(104); width: root.P(modelData.w); height: root.P(20); radius: height / 2
            color: root.bTN
            Text { anchors.centerIn: parent; text: parent.modelData.t; color: "#ffffff"; font.pixelSize: root.P(9); font.weight: Font.DemiBold }
            TapHandler { onTapped: field.forceActiveFocus() }
        }
    }

    // ---- right: the list card ----
    Rectangle {
        x: root.P(122); y: root.P(31); width: root.P(255); height: root.P(93); radius: root.P(12)
        color: root.cARD
    }
    Rectangle { // compose field (128,34,193,18)
        x: root.P(128); y: root.P(34); width: root.P(193); height: root.P(18); radius: root.P(9)
        color: Qt.rgb(34/255, 34/255, 37/255)
        C.TextField {
            id: field
            objectName: "todoField"
            anchors.fill: parent; leftPadding: root.P(8); topPadding: 0; bottomPadding: 0
            background: null; color: "#ffffff"; font.pixelSize: root.P(9.5)
            placeholderText: "写下一件事，回车添加"; placeholderTextColor: root.dIM
            onAccepted: { if (text.trim() !== "" && root.hub) root.hub.activate(root.card.id, "add:" + text.trim()); text = "" }
        }
    }
    Text { x: root.P(348.5) - width / 2; y: root.P(43) - height / 2; text: "添加"; color: root.gRAY; font.pixelSize: root.P(10.5)
        TapHandler { onTapped: field.accepted() } }
    Text { // empty
        visible: root.total === 0
        x: root.P(249.5) - width / 2; y: root.P(88) - height / 2
        text: "今天还没有安排"; color: root.gRAY; font.pixelSize: root.P(12); font.weight: Font.DemiBold
    }
    Repeater {
        model: root.shown
        Item {
            id: row
            objectName: "todoRow"
            required property var modelData
            required property int index
            readonly property real cy: root.P(63 + index * 15)
            Rectangle { // check ring r 5.2
                x: root.P(136 - 5.2); y: row.cy - height / 2; width: root.P(10.4); height: width; radius: width / 2
                color: row.modelData.done ? root.gREEN : "transparent"
                border.width: row.modelData.done ? 0 : root.P(1.3); border.color: root.gRAY
                Text { anchors.centerIn: parent; visible: row.modelData.done; text: "✓"; color: "#000000"; font.pixelSize: root.P(7); font.weight: Font.Bold }
                TapHandler { onTapped: root.act(row.modelData.action) }
            }
            Text {
                x: root.P(150); y: row.cy - height / 2; width: root.P(179)
                text: row.modelData.title + (row.modelData.sub ? "  <font color='#6e6e76' size='1'>" + row.modelData.sub + "</font>" : "")
                textFormat: Text.StyledText
                color: row.modelData.done ? root.dIM : "#ffffff"; font.strikeout: row.modelData.done
                font.pixelSize: root.P(root.bODY); elide: Text.ElideRight
            }
            Text { x: root.P(330) - width / 2; y: row.cy - height / 2; text: row.modelData.time || ""; color: root.dIM; font.pixelSize: root.P(8) }
            Text { x: root.P(361.5) - width / 2; y: row.cy - height / 2; text: "×"; color: root.dIM; font.pixelSize: root.P(11)
                TapHandler { onTapped: root.act("remove:" + row.modelData.id) } }
        }
    }
    Text {
        visible: root.total > 4
        x: root.P(369) - width; y: root.P(122) - height
        text: "共 " + root.total + " 项 · 滚轮查看"; color: root.dIM; font.pixelSize: root.P(9)
    }
    WheelHandler {
        onWheel: ev => root.first = Math.max(0, Math.min(Math.max(0, root.total - 4), root.first + (ev.angleDelta.y < 0 ? 1 : -1)))
    }
}
