// TodoPage: 岛仔's 待办清单 page 1:1 (daozai src/pages.rs:1334-1606, ref/todo.png; BASELINE §2.5). Left: done/total
// in HERO bold (done GREEN when all done) with "/n" 16 GRAY, 已完成, a 41-wide GREEN bar, 加一个 / 改一下 capsules.
// Right: the list card TODO_LIST_RECT (122,31)-(377,124) with the compose field + 添加, rows of check ring, title, ×,
// and 共 n 项 · 滚轮查看. Data: the agenda card's todo items (card.detail.items kind "todo"), actions done:<id>.
//   TodoPage { card: agendaCard; hub: Hub }   (page width 419, height 140)
import QtQuick
import QtQuick.Controls.Basic as C
import HxUi

// "dzwheel.js", not "../": pages/ is flattened into the IslandUi module (CMakeLists QT_RESOURCE_ALIAS), so "../"
// pointed outside it in the AppImage (a black 无线设备 page, #174); qml/pages/dzwheel.js links ../dzwheel.js for the source tree
import "dzwheel.js" as W

Item {
    id: root
    objectName: "todoPage"
    property var card
    property QtObject hub
    readonly property string pageTitle: "待办"
    readonly property string pageTitleAccent: "清单"
    readonly property color pageTitleAccentColor: gREEN
    readonly property var headerActions: []

    readonly property color gREEN: Qt.rgba(48/255, 209/255, 88/255, 1)       // daozai src/theme.rs GREEN
    readonly property color gRAY: Qt.rgba(178/255, 178/255, 186/255, 1)      // daozai src/theme.rs:27 GRAY
    readonly property color bTN: Qt.rgba(40/255, 40/255, 43/255, 1)          // daozai src/theme.rs:29 BTN
    readonly property color cARD: Qt.rgba(22/255, 22/255, 24/255, 1)         // daozai src/theme.rs CARD
    readonly property color dIM: Qt.rgba(110/255, 110/255, 118/255, 1)       // daozai src/theme.rs DIM
    readonly property real hERO: 29                                      // daozai src/theme.rs:66
    readonly property real bODY: 11.5                                    // daozai src/theme.rs:67
    readonly property real sMALL: 11                                     // daozai src/theme.rs:68
    readonly property real u: width / 419
    function dp(v) { return v * u }

    readonly property var detail: (card && card.detail) || ({})
    readonly property var todos: (detail.items || []).filter(r => r.kind === "todo")
    readonly property int done: todos.filter(r => r.done).length
    readonly property int total: todos.length
    property bool composing: false

    implicitWidth: 419
    implicitHeight: 140 * u
    // the agenda provider's today card (agenda/today, ExpandedView gives it): actions done:<id> / delete:<id>, a new todo
    // is an answer (agenda_provider.cpp answer → parseTodoInput, the same as `hx-island todo add`)
    readonly property string cardId: (card && card.id) || ""
    function act(id) { if (root.hub && id && root.cardId) root.hub.activate(root.cardId, id) }
    function add(text) { if (root.hub && root.cardId && text.trim() !== "") root.hub.answer(root.cardId, text.trim()) }

    // ---- left: the count ----
    Row {
        x: root.dp(44); y: root.dp(64) - root.dp(root.hERO) * 1.1
        Text { text: root.done; color: root.total > 0 && root.done === root.total ? root.gREEN : "#ffffff"
            font.pixelSize: root.dp(root.hERO); font.weight: Font.Bold; font.features: { "tnum": 1 } }
        Text { anchors.baseline: parent.children[0].baseline; text: "/" + root.total; color: root.gRAY
            font.pixelSize: root.dp(16); font.features: { "tnum": 1 } }
    }
    Text { x: root.dp(44); y: root.dp(79) - root.dp(11); text: "已完成"; color: root.gRAY; font.pixelSize: root.dp(root.sMALL) }
    Rectangle { x: root.dp(44); y: root.dp(85); width: root.dp(41); height: root.dp(3); radius: height / 2; color: Qt.rgba(34/255, 34/255, 37/255, 1)
        Rectangle { width: root.total > 0 ? parent.width * root.done / root.total : 0; height: parent.height; radius: parent.radius; color: root.gREEN } }
    Repeater {
        model: [{ x: 42, w: 73, t: "＋ 加一个" }, { x: 121, w: 67, t: "✎ 改一下" }]
        Rectangle {
            required property var modelData
            x: root.dp(modelData.x); y: root.dp(96); width: root.dp(modelData.w); height: root.dp(25); radius: height / 2
            color: root.bTN
            Text { anchors.centerIn: parent; text: parent.modelData.t; color: "#ffffff"; font.pixelSize: root.dp(11.5); font.weight: Font.DemiBold }
            TapHandler { onTapped: { root.composing = true; field.forceActiveFocus() } }
        }
    }

    // ---- right: the list card ----
    Rectangle {
        x: root.dp(197); y: root.dp(31); width: root.dp(180); height: root.dp(92); radius: root.dp(12)
        color: root.cARD
    }
    Rectangle { // compose field (128,34,193,18)
        visible: root.composing
        x: root.dp(203); y: root.dp(34); width: root.dp(130); height: root.dp(18); radius: root.dp(9)
        color: Qt.rgba(34/255, 34/255, 37/255, 1)
        C.TextField {
            id: field
            objectName: "todoField"
            anchors.fill: parent; leftPadding: root.dp(8); topPadding: 0; bottomPadding: 0
            background: null; color: "#ffffff"; font.pixelSize: root.dp(9.5)
            placeholderText: "写下一件事，回车添加"; placeholderTextColor: root.dIM
            onActiveFocusChanged: if (!activeFocus && text === "") root.composing = false
            onAccepted: { root.add(text); text = "" }
        }
    }
    Text { visible: root.composing; x: root.dp(355) - width / 2; y: root.dp(43) - height / 2; text: "添加"; color: root.gRAY; font.pixelSize: root.dp(10.5)
        TapHandler { onTapped: field.accepted() } }
    Column { // empty: the next step is right here (#174), 「＋ 添加待办」 opens the field
        objectName: "todoEmpty"
        visible: root.total === 0 && !root.composing
        x: root.dp(287) - width / 2; y: root.dp(77) - height / 2
        spacing: root.dp(6)
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "今天还没有安排"; color: root.gRAY; font.pixelSize: root.dp(12); font.weight: Font.DemiBold }
        Rectangle {
            objectName: "todoAddFirst"
            anchors.horizontalCenter: parent.horizontalCenter
            width: addFirst.implicitWidth + root.dp(20); height: root.dp(22); radius: height / 2
            color: root.bTN
            Text { id: addFirst; anchors.centerIn: parent; text: "＋ 添加待办"; color: "#ffffff"; font.pixelSize: root.dp(10.5); font.weight: Font.DemiBold }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: { root.composing = true; field.forceActiveFocus() } }
        }
    }
    // the rows are a real list so the wheel scrolls them before it turns a page (DzWheelPager, #132); it rests on a row
    ListView {
        id: list
        objectName: "todoList"
        x: root.dp(197); y: root.dp(root.composing ? 49 : 35); width: root.dp(180); height: root.dp(22) * (root.composing ? 2 : 3)
        clip: true
        model: root.total
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height + 0.5
        property real startY: 0
        onMovementStarted: { snap.stop(); startY = contentY }
        onMovementEnded: {
            snap.to = W.snapTarget(contentY, startY, root.dp(22), Math.max(0, contentHeight - height))
            snap.restart()
        }
        NumberAnimation on contentY { id: snap; running: false; duration: 160; easing.type: Easing.OutCubic }
        delegate: Item {
            id: row
            objectName: "todoRow"
            required property int index
            readonly property var modelData: root.todos[index] || ({})
            readonly property real cy: height / 2
            width: list.width; height: root.dp(22)
            Rectangle { // check ring r 5.2
                x: root.dp(14.5 - 6); y: row.cy - height / 2; width: root.dp(12); height: width; radius: width / 2
                color: row.modelData.done ? root.gREEN : "transparent"
                border.width: row.modelData.done ? 0 : root.dp(1.3); border.color: root.gRAY
                Text { anchors.centerIn: parent; visible: !!row.modelData.done; text: "✓"; color: "#000000"; font.pixelSize: root.dp(7); font.weight: Font.Bold }
                TapHandler { onTapped: root.act(row.modelData.action) }
            }
            Text {
                x: root.dp(25); y: row.cy - height / 2; width: root.dp(108)
                text: (row.modelData.title || "") + (row.modelData.sub ? "  <font color='#6e6e76' size='1'>" + row.modelData.sub + "</font>" : "")
                textFormat: Text.StyledText
                color: row.modelData.done ? root.dIM : "#ffffff"; font.strikeout: !!row.modelData.done
                font.pixelSize: root.dp(root.bODY); elide: Text.ElideRight
            }
            Icon { x: root.dp(144) - width / 2; y: row.cy - height / 2; name: "clock"; size: root.dp(10); color: root.gRAY }
            Text { x: root.dp(164) - width / 2; y: row.cy - height / 2; text: "×"; color: root.dIM; font.pixelSize: root.dp(11)
                TapHandler { onTapped: root.act(row.modelData.remove || ("delete:" + row.modelData.id)) } }
        }
    }
    Text {
        visible: root.total > 3
        x: root.dp(369) - width; y: root.dp(122) - height
        text: "共 " + root.total + " 项 · 滚轮查看"; color: root.dIM; font.pixelSize: root.dp(9)
    }
}
