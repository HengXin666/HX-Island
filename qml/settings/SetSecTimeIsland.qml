// 时光岛 (daozai src/extras.rs:3592-3632).
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    readonly property bool on: sec.s.moduleOn("time-island")
    SetFeatureHeader { icon: "time-island"; name: "时光岛"; description: "拖动时间轴，查看天气与安排"; on: sec.on; onOpen: sec.s.openPage("time-island"); onEnable: sec.s.setModule("time-island", true) }
    SetLabel { text: "关联功能" }
    SetCard {
        enabled: sec.on
        Repeater {
            model: [{ key: "weather", name: "天气", text: "显示逐小时预报，关闭后仍有昼夜风景", section: "weather" },
                    { key: "calendar", name: "日程", text: "查看未来 24 小时的日程，含全天安排", section: "calendar" },
                    { key: "tasks", name: "待办", text: "查看未完成的待办，含未设提醒的事项", section: "tasks" }]
            ColumnLayout {
                id: rel
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: 8
                SetSeparator { visible: rel.index > 0 }
                Item {
                    Layout.fillWidth: true
                    implicitHeight: Math.max(28, t.implicitHeight + 4)
                    Column {
                        id: t
                        y: 2; width: parent.width - 140
                        spacing: 2
                        SetText { width: parent.width; px: 13; text: rel.modelData.name }
                        SetText { width: parent.width; px: 11.5; color: SetPal.rowDesc; wrapMode: Text.Wrap; text: rel.modelData.text }
                    }
                    Row {
                        anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                        spacing: 8
                        SetChip { on: sec.s.moduleOn(rel.modelData.key); anchors.verticalCenter: parent.verticalCenter }
                        SetButton { text: "设置 ›"; onClicked: sec.s.go(rel.modelData.section) }
                    }
                }
            }
        }
        SetHint { text: "有多项安排时，点击岛上的日程或待办可展开列表。" }
        SetSeparator {}
        SetControlRow {
            title: "快捷入口"
            SetCombo {
                width: 170
                value: sec.s.val("time_island.shortcut", "focus")
                options: [{ value: "", label: "隐藏" }, { value: "music", label: "音乐" }, { value: "focus", label: "专注" }, { value: "health", label: "健康" },
                          { value: "shelf", label: "置物架" }, { value: "tasks", label: "待办" }, { value: "calendar", label: "日程" }, { value: "weather", label: "天气" }]
                onPicked: v => sec.s.put("time_island.shortcut", v)
            }
        }
        SetHint { text: "选择时光岛底部的快捷入口。所选页面关闭后，入口自动隐藏。" }
    }
}
