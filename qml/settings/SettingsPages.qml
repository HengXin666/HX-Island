// SettingsPages: 页面管理: which pages the expanded island shows and in what order. Drag a row by its handle to move
// it, the switch hides or shows it; both go to config.json as pages.order and pages.enabled (a hidden page keeps
// its data). The island applies them (t1).
import QtQuick
import QtQuick.Layouts
import HxUi

Page {
    id: root
    required property QtObject controller
    title: "页面管理"
    subtitle: "拖动左侧把手调整顺序, 开关决定页面是否出现在展开的岛上"
    readonly property int rowH: 48

    ListModel { id: rows }
    function load() {
        rows.clear()
        for (const p of root.controller.pages)
            rows.append({ pid: p.id, title: p.title, icon: p.icon, on: p.enabled })
    }
    function save() {
        const order = [], enabled = {}
        for (let i = 0; i < rows.count; ++i) {
            const r = rows.get(i)
            order.push(r.pid)
            if (!r.on)
                enabled[r.pid] = false // unlisted = on
        }
        root.controller.setPages(order, enabled)
    }
    Component.onCompleted: load()

    Card {
        title: "页面"
        padding: Theme.space3
        Column {
            id: list
            objectName: "pageList"
            Layout.fillWidth: true
            Repeater {
                model: rows
                Item {
                    id: row
                    required property int index
                    required property string pid
                    required property string title
                    required property string icon
                    required property bool on
                    width: list.width
                    height: root.rowH
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radiusMd
                        color: drag.pressed ? Theme.accent : "transparent"
                        border.width: drag.pressed ? 1 : 0
                        border.color: Theme.border
                    }
                    Rectangle {
                        visible: row.index > 0
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.leftMargin: Theme.space3
                        anchors.rightMargin: Theme.space3
                        height: 1
                        color: Theme.border
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.space2
                        anchors.rightMargin: Theme.space3
                        spacing: Theme.space3
                        Item {
                            Layout.preferredWidth: 28
                            Layout.fillHeight: true
                            Icon {
                                anchors.centerIn: parent
                                name: "chevrons-up-down"
                                size: 16
                                color: drag.pressed ? Theme.foreground : Theme.mutedForeground
                            }
                            MouseArea {
                                id: drag
                                anchors.fill: parent
                                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                                preventStealing: true
                                onPositionChanged: mouse => {
                                    if (!pressed)
                                        return
                                    const y = row.y + mapToItem(row, mouse.x, mouse.y).y
                                    const to = Math.max(0, Math.min(rows.count - 1, Math.floor(y / root.rowH)))
                                    if (to !== row.index)
                                        rows.move(row.index, to, 1)
                                }
                                onReleased: root.save()
                            }
                        }
                        Icon { name: row.icon; size: 18; color: row.on ? Theme.foreground : Theme.textFaint }
                        Text {
                            Layout.fillWidth: true
                            text: row.title
                            color: row.on ? Theme.foreground : Theme.textFaint
                            font.pixelSize: Theme.fontBody
                            elide: Text.ElideRight
                        }
                        Text {
                            text: row.on ? "显示" : "已隐藏"
                            color: Theme.textFaint
                            font.pixelSize: Theme.fontCaption
                        }
                        ToggleSwitch {
                            objectName: "pageSwitch-" + row.pid
                            checked: row.on
                            onToggled: { rows.setProperty(row.index, "on", checked); root.save() }
                        }
                    }
                }
            }
        }
    }
    Text {
        Layout.fillWidth: true
        text: "页面只在有内容时出现: 没在放歌就没有音乐页, 托盘页要在岛的 [tray] 里开着"
        color: Theme.textFaint
        font.pixelSize: Theme.fontCaption
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }
}
