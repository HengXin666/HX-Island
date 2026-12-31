// StatPage: a progress or stat card (HX-Hako backup, HX-webx services, system stats): header with the big value,
// a thin bar with the percentage when the card has progress, the actions as labels.
// The system performance card (top: detail.cpu / mem) and the network card (net: detail.up / down) lay out as
// 岛仔's overview: two equal tiles, a coloured dot and label, the big number, a meta line and a level bar.
//   StatPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    property var card
    // page contract (ROUTE.md / BASELINE §2)
    readonly property real pageWidth: 419
    readonly property real pageHeight: 360 // daozai src/app.rs:3370
    readonly property string pageTitle: "系统"
    readonly property string pageTitleAccent: "性能"
    readonly property color pageTitleAccentColor: "#63dacf" // daozai src/performance_ui.rs:21 CPU_COLOR
    readonly property var headerActions: [{ "text": "刷新", "action": "stat.refresh" }]
    property QtObject hub
    readonly property var d: card.detail || ({})
    readonly property bool perf: card.provider === "top" && d.cpu !== undefined
    readonly property bool net: card.provider === "net" && d.down !== undefined
    readonly property bool hasProgress: card.progress >= 0 && !perf
    spacing: Theme.space3

    // one metric: dot + label (+ meta at the right), the number (+ unit), a level bar when it has one
    component Tile: Rectangle {
        id: tile
        property string label
        property string meta
        property string glyph
        property color accent
        property string number
        property string unit
        property real level: -1
        Layout.fillWidth: true
        Layout.preferredWidth: 1 // equal halves whatever the numbers
        Layout.minimumWidth: 0
        implicitHeight: col.implicitHeight + 2 * Theme.space3
        radius: Theme.radiusMd
        color: "#161618"
        ColumnLayout {
            id: col
            anchors.fill: parent
            anchors.margins: Theme.space3
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Rectangle { visible: tile.glyph === ""; width: 6; height: 6; radius: 3; color: tile.accent }
                Icon { visible: tile.glyph !== ""; name: tile.glyph; size: 13; color: tile.accent; strokeWidth: 2.4 }
                Text {
                    text: tile.label
                    color: Qt.rgba(1, 1, 1, 0.55)
                    font.pixelSize: Theme.fontCaption
                }
                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: tile.meta
                    horizontalAlignment: Text.AlignRight
                    color: Qt.rgba(1, 1, 1, 0.4)
                    font.pixelSize: Theme.fontCaption
                    font.features: { "tnum": 1 }
                    elide: Text.ElideLeft
                }
            }
            Item { // the number, its unit on the same baseline (岛仔: 26 px figure, 11 px "%")
                Layout.fillWidth: true
                implicitHeight: num.implicitHeight
                Text {
                    id: num
                    width: Math.min(implicitWidth, parent.width - (unitText.visible ? unitText.implicitWidth + 3 : 0))
                    text: tile.number
                    color: tile.number === "–" ? Qt.rgba(1, 1, 1, 0.4) : "#ffffff"
                    font.pixelSize: tile.unit !== "" ? Theme.fontDisplay : Theme.fontStat
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                    elide: Text.ElideRight
                }
                Text {
                    id: unitText
                    visible: tile.unit !== ""
                    anchors.left: num.right
                    anchors.leftMargin: 3
                    anchors.baseline: num.baseline
                    text: tile.unit
                    color: Qt.rgba(1, 1, 1, 0.55)
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                }
            }
            Rectangle {
                visible: tile.level >= 0
                Layout.fillWidth: true
                implicitHeight: 5
                radius: 2.5
                color: Qt.rgba(1, 1, 1, 0.12)
                Rectangle {
                    width: tile.level > 0 ? Math.max(parent.height, parent.width * Math.min(1, tile.level / 100)) : 0
                    height: parent.height; radius: parent.radius
                    color: tile.accent
                    Behavior on width { enabled: !Theme.reducedMotion; NumberAnimation { duration: Theme.durBase; easing.type: Easing.OutCubic } }
                }
            }
        }
    }

    PageHeader {
        Layout.fillWidth: true
        icon: Island.glyph(root.card)
        tint: root.card.urgency >= 2 ? Theme.warning : "#ffffff"
        title: root.perf ? "系统性能" : root.card.title || ""
        subtitle: root.perf ? (root.d.problems > 0 ? "HX-Top 发现 " + root.d.problems + " 个问题"
                                                   : root.d.problems === 0 ? "HX-Top · 没有问题" : "")
                            : root.card.subtitle || ""
        trailing: root.perf || root.net ? ""
                : root.card.kind === "progress" && root.hasProgress ? Math.round(root.card.progress * 100) + "%"
                : root.card.value || ""
    }
    RowLayout {
        visible: root.perf
        Layout.fillWidth: true
        spacing: Theme.space2
        Tile {
            label: "CPU"
            accent: Theme.chart2
            number: root.d.cpu >= 0 ? String(root.d.cpu) : "–"
            unit: root.d.cpu >= 0 ? "%" : ""
            level: root.d.cpu >= 0 ? root.d.cpu : -1
        }
        Tile {
            label: "内存"
            meta: root.d.memText || ""
            accent: Theme.chart3
            number: root.d.mem >= 0 ? String(root.d.mem) : "–"
            unit: root.d.mem >= 0 ? "%" : ""
            level: root.d.mem >= 0 ? root.d.mem : -1
        }
    }
    RowLayout {
        visible: root.net
        Layout.fillWidth: true
        spacing: Theme.space2
        Tile { label: "下行"; glyph: "arrow-down"; accent: Theme.info; number: root.d.down || "–" }
        Tile { label: "上行"; glyph: "arrow-up"; accent: Theme.brand; number: root.d.up || "–" }
    }
    LiveProgress {
        Layout.fillWidth: true
        visible: root.hasProgress
        implicitHeight: 5
        progress: root.hasProgress ? root.card.progress : 0
        color: root.card.kind === "progress" ? Theme.brand : "#ffffff"
    }
    ActionBar {
        Layout.fillWidth: true
        actions: root.card.actions || []
        openLabel: root.card.openApp ? "打开" : ""
        onTriggered: id => root.hub.activate(root.card.id, id)
        onOpenRequested: root.hub.openApp(root.card.id)
    }
}
