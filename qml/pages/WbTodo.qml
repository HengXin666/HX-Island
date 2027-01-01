// WbTodo: the workbench's 待办 section, as 岛仔's 待办清单: "1/3 已完成" on the left with 加一个 and 改一下, today's
// todos on the right (open ones first), each a ring to tick it off (tap again to undo), its title, its repeat in the
// accent and its time. 加一个 turns the card into a field that takes a todo in words ("15:00 写周报", "每天 9:00
// 站会", agenda provider answer()); 改一下 shows an x on every row to delete it. Water (饮水) keeps its +1 on the
// headline's second line while it is on.
//   WbTodo { wb: page; card: agendaCard }
import QtQuick
import HxUi

import "workbench.js" as Wb

Item {
    id: root
    objectName: "wbTodo"
    required property Item wb
    property var card: null
    property bool adding: false
    property bool editing: false
    readonly property var detail: card && card.detail ? card.detail : ({})
    readonly property var todos: {
        const all = Wb.rows(card, "todo")
        return all.filter(r => !r.done).concat(all.filter(r => r.done))
    }
    readonly property int done: todos.filter(r => r.done).length
    readonly property var water: detail.water || ({})
    readonly property string error: detail.error || ""

    function add(text) {
        if (text.trim() === "" || !wb.hub || !card)
            return
        wb.hub.answer(card.id, text)
        Qt.callLater(() => {
            if (!root.error) { // a mistake stays in the field to be fixed
                field.text = ""
                root.adding = false
            }
        })
    }
    onAddingChanged: if (adding) { editing = false; Qt.callLater(() => field.forceActiveFocus()) }

    Item { // the left column under the switch
        x: 0
        y: root.wb.switchH + 2
        width: root.wb.leftW
        height: root.height - y
        WbHero {
            id: hero
            width: parent.width
            value: root.done + "/" + root.todos.length
            caption: root.todos.length && root.done === root.todos.length ? "全部完成" : "已完成"
            hot: root.todos.length > 0 && root.done === root.todos.length
            accent: root.wb.accent
            detail: root.water.enabled ? "喝水 " + (root.water.count || 0) + "/" + (root.water.goal || 0) : ""
            TapHandler { // the water line: one more cup
                enabled: !!root.water.enabled
                onTapped: root.wb.act(root.card, "water-drink")
            }
        }
        Row {
            anchors.bottom: parent.bottom
            width: parent.width
            spacing: 8
            WbPill {
                objectName: "wbTodoAdd"
                iconName: root.adding ? "x" : "plus-fill"
                text: root.adding ? "取消" : "加一个"
                accent: root.wb.accent
                onClicked: root.adding = !root.adding
            }
            WbPill {
                objectName: "wbTodoEdit"
                visible: !root.adding && root.todos.length > 0
                iconName: root.editing ? "check" : "pencil"
                text: root.editing ? "好了" : "改一下"
                on: root.editing
                accent: root.wb.accent
                onClicked: root.editing = !root.editing
            }
        }
    }

    WbCard {
        visible: !root.adding
        x: root.wb.leftW + root.wb.gap
        width: root.width - x
        height: root.height
        model: root.todos
        empty: "今天还没有待办, 点「加一个」"
        delegate: Item {
            id: row
            objectName: "wbTodoRow"
            required property var modelData
            readonly property bool done: !!modelData.done
            width: ListView.view.width - (ListView.view.more ? 6 : 0)
            height: 32
            Rectangle {
                anchors.fill: parent
                radius: 8
                color: hover.hovered ? Qt.rgba(1, 1, 1, 0.05) : "transparent"
            }
            HoverHandler { id: hover }
            Rectangle { // the ring: tap to tick off, or back on
                id: tick
                x: 6
                anchors.verticalCenter: parent.verticalCenter
                width: 18; height: 18; radius: 9
                color: row.done ? root.wb.accent : "transparent"
                border.width: row.done ? 0 : 1.6
                border.color: tickHover.hovered ? "#d1d1d6" : "#8e8e93"
                Icon { visible: row.done; anchors.centerIn: parent; name: "check"; size: 12; strokeWidth: 3; color: "#000000" }
                HoverHandler { id: tickHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.wb.act(root.card, row.modelData.action) }
                Accessible.role: Accessible.CheckBox
                Accessible.name: row.modelData.title || ""
            }
            Text {
                x: tick.x + tick.width + 8
                width: trail.x - 8 - x
                anchors.verticalCenter: parent.verticalCenter
                text: row.modelData.title || ""
                color: row.done ? "#6e6e73" : "#ffffff"
                font.pixelSize: 14
                font.strikeout: row.done
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            Row { // the repeat and the time; while editing, the x that deletes
                id: trail
                anchors.right: parent.right
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6
                Text {
                    visible: !root.editing && text !== ""
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, row.width * 0.24)
                    text: row.modelData.sub || ""
                    color: row.done ? "#5a5a5e" : root.wb.accent
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
                Text {
                    visible: !root.editing
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.time || ""
                    color: root.wb.muted
                    font.pixelSize: 12
                    font.features: { "tnum": 1 }
                }
                GlyphButton {
                    objectName: "wbTodoDelete"
                    visible: root.editing && !!row.modelData.remove
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "x"
                    size: 14
                    color: hover.hovered ? "#ff6b6b" : Qt.rgba(1, 1, 1, 0.7)
                    tip: "删除这项待办"
                    onClicked: root.wb.act(root.card, row.modelData.remove)
                }
            }
        }
    }

    Rectangle { // 加一个: the field in place of the list
        visible: root.adding
        x: root.wb.leftW + root.wb.gap
        width: root.width - x
        height: root.height
        radius: 14
        color: "#1c1c1e"
        TextField {
            id: field
            objectName: "wbTodoField"
            x: 10; y: 12
            width: parent.width - 20
            size: "sm"
            iconName: "plus"
            placeholderText: root.detail.placeholder || "15:00 写周报"
            error: root.error !== ""
            Accessible.name: "加待办"
            onAccepted: root.add(text)
            Keys.onEscapePressed: root.adding = false
        }
        Text {
            x: 12
            anchors.top: field.bottom
            anchors.topMargin: 8
            width: parent.width - 24
            text: root.error || "时间 + 事情, 回车加上; 每天 / 每周一三五 / 工作日 也行"
            color: root.error ? "#ff8a8a" : "#8e8e93"
            font.pixelSize: 12
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
        }
    }
}
