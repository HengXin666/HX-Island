// SysPage: 系统性能, 岛仔's device-status page (docs/images/readme/device-status.png) inside the frame's content area:
// three equal dark tiles side by side, each a coloured dot and its name, the big figure, a grey line under it:
//   CPU   (HX-Top: detail.cpu, the card's value as the meta, e.g. the temperature), a level bar standing at its right
//   内存  (detail.mem, detail.memText), a level bar
//   网络  ↓ large and ↑ under it (net: detail.down / up, else the HX-Pxy card's "↑… ↓…" value), the proxy node
//         under them and the system proxy switch as a capsule at the tile's top right (HX-Pxy's toggle action)
// Every other card of the page (HX-Hako's backup, HX-webx, HX-Tokei's day, a running job) is one row of a dark list
// card at the right (spec §4's right-hand card): its glyph, its name, its figure bold at the right; a tap opens its
// app. So 系统性能 is ONE stop however many sources report (HX-Island#80 p7); with a list card the tiles slim down
// (CPU and memory share one tile). This page takes the place of StatPage and ProxyPage. A tile whose card is missing
// shows "–", so the page keeps its shape while a provider is starting.
//   SysPage { card: stopCard; cards: pageCards; hub: Hub }   (or perf / net / proxy set directly)
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

Item {
    id: root
    objectName: "sysPage"
    // the frame gives the stop's card and every card on the page (island.js pageDefs.stat: HX-Top, the network and
    // HX-Pxy are the tiles, pageDefs.stat.own; the rest are the list card's rows)
    property var card: ({})
    property var cards: []
    readonly property var find: (prov, pred) => (cards || []).find(c => c && c.provider === prov && (!pred || pred(c))) || null
    property var perf: find("top")  // HX-Top's card
    property var net: find("net")   // the network card
    property var proxy: find("pxy", c => (c.actions || []).some(a => a.id === "toggle" || a.id === "system-proxy")) || find("pxy")
    readonly property var others: (cards || []).filter(c => c && Island.pageDefs.stat.own.indexOf(c.provider) < 0)
    readonly property bool listed: others.length > 0
    property QtObject hub
    readonly property var titleParts: ["系统", "性能"]
    readonly property color accent: Island.pageDefs.stat.accent
    readonly property var pd: (perf && perf.detail) || ({})
    readonly property var nd: (net && net.detail) || ({})
    readonly property var pxySpeed: proxy ? Island.speeds(proxy.value) : null
    readonly property string down: nd.down || (pxySpeed ? pxySpeed.down : "")
    readonly property string up: nd.up || (pxySpeed ? pxySpeed.up : "")
    readonly property var toggle: proxy ? (proxy.actions || []).find(a => a.id === "toggle" || a.id === "system-proxy") || null : null
    readonly property color tile: Island.style.card
    readonly property color muted: Island.style.dim

    implicitWidth: 440
    implicitHeight: 110

    // a row's name: the card's title, with its app in front when the title alone says little (HX-Tokei's 「今日」)
    function rowName(c) {
        const t = c.title || ""
        const p = String(c.provider || "").replace(/^dbus:/, "")
        const app = /^hx-/i.test(p) ? "HX-" + p.charAt(3).toUpperCase() + p.slice(4) : p
        const shortApp = app.replace(/^HX-/, "")
        return t.length <= 3 && shortApp !== "" && t.indexOf(app) < 0 ? shortApp + " " + t : t
    }

    // "9.8 / 31.0 GB" -> "21.2 GB": what is left, as 岛仔's 可用 line; "" when memText does not read that way
    function memFree() {
        const m = /([\d.]+)\s*\/\s*([\d.]+)\s*(\S+)/.exec(root.pd.memText || "")
        if (!m)
            return ""
        const free = Math.max(0, parseFloat(m[2]) - parseFloat(m[1]))
        return free.toFixed(1) + " " + m[3]
    }

    // what the network tile says under the speeds: the proxy node (its subtitle's first part), else the interfaces
    function netLine() {
        if (root.proxy && root.proxy.subtitle)
            return root.proxy.subtitle
        return root.net ? root.net.subtitle || "" : ""
    }

    RowLayout {
        anchors.fill: parent
        spacing: root.listed ? 6 : 8
        Metric {
            visible: !root.listed
            objectName: "sysCpu"
            label: "CPU"
            dot: Theme.chart2
            meta: root.perf && root.perf.value ? root.perf.value : ""
            number: root.pd.cpu >= 0 ? String(Math.round(root.pd.cpu)) : "–"
            unit: root.pd.cpu >= 0 ? "%" : ""
            line: root.perf ? root.perf.title === "系统" ? "HX-Top" : root.perf.title || "HX-Top" : "等待 HX-Top"
            footLabel: root.pd.problems >= 0 ? "发现问题" : ""
            footValue: root.pd.problems >= 0 ? String(root.pd.problems) : ""
            footColor: root.pd.problems > 0 ? Theme.warning : "#ffffff"
            level: root.pd.cpu >= 0 ? root.pd.cpu / 100 : -1
        }
        Metric {
            visible: !root.listed
            objectName: "sysMem"
            label: "内存"
            dot: Theme.chart3
            number: root.pd.mem >= 0 ? String(Math.round(root.pd.mem)) : "–"
            unit: root.pd.mem >= 0 ? "%" : ""
            line: root.pd.memText || ""
            footLabel: root.memFree() !== "" ? "可用" : ""
            footValue: root.memFree()
            level: root.pd.mem >= 0 ? root.pd.mem / 100 : -1
        }
        Rectangle { // with a list card: CPU and memory share one tile, a row each (dot, name, figure, a level line)
            objectName: "sysPerfPair"
            visible: root.listed
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 0.92
            Layout.minimumWidth: 0
            radius: Island.style.cardRadius
            color: root.tile
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.06)
            Column {
                anchors.fill: parent
                anchors.margins: 9
                anchors.topMargin: 10
                spacing: 8
                PairRow { label: "CPU"; dot: Theme.chart2; value: root.pd.cpu !== undefined ? root.pd.cpu : -1; meta: root.perf && root.perf.value ? root.perf.value : "" }
                PairRow { label: "内存"; dot: Theme.chart3; value: root.pd.mem !== undefined ? root.pd.mem : -1; meta: root.memFree() !== "" ? "可用 " + root.memFree() : root.pd.memText || "" }
            }
        }
        Rectangle { // the network tile: speeds, the node, the system proxy switch
            objectName: "sysNet"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.listed ? 1.02 : 1
            Layout.minimumWidth: 0
            radius: Island.style.cardRadius
            color: root.tile
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.06)
            Item {
                anchors.fill: parent
                anchors.margins: root.listed ? 9 : 11
                Row {
                    id: netHead
                    spacing: 6
                    width: parent.width - (pxySwitch.visible ? pxySwitch.width + 6 : 0)
                    Rectangle { anchors.verticalCenter: parent.verticalCenter; width: 7; height: 7; radius: 3.5; color: Theme.info }
                    Text {
                        text: "网络"
                        color: "#d1d1d6"
                        font.pixelSize: Theme.fontBody
                        font.weight: Font.Medium
                    }
                }
                Rectangle { // 系统代理: accent while on, tap toggles
                    id: pxySwitch
                    objectName: "sysProxy"
                    visible: !!root.toggle
                    anchors.right: parent.right
                    anchors.verticalCenter: netHead.verticalCenter
                    width: pxyLabel.implicitWidth + 16
                    height: 20
                    radius: 10
                    readonly property bool on: !!root.proxy && !!root.proxy.active
                    color: on ? root.accent : Island.style.button
                    opacity: pxyTap.pressed ? 0.75 : 1
                    Text {
                        id: pxyLabel
                        anchors.centerIn: parent
                        text: "代理"
                        color: pxySwitch.on ? "#000000" : "#d1d1d6"
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.DemiBold
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { id: pxyTap; onTapped: if (root.hub && root.toggle) root.hub.activate(root.proxy.id, root.toggle.id) }
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: "系统代理"
                    Accessible.checked: on
                }
                Column {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    spacing: 1
                    Speed { objectName: "sysDown"; glyph: "arrow-down"; ink: Theme.info; value: root.down; big: true }
                    Speed { objectName: "sysUp"; glyph: "arrow-up"; ink: root.accent; value: root.up; big: false }
                    Text {
                        width: parent.width
                        text: root.netLine()
                        textFormat: Text.PlainText
                        color: root.muted
                        font.pixelSize: Theme.fontSmall
                        elide: Text.ElideRight
                    }
                }
            }
        }
        Rectangle { // the other sources: one row each (glyph, name, figure), scrolling past four
            objectName: "sysOthers"
            visible: root.listed
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 1.3
            Layout.minimumWidth: 0
            radius: Island.style.cardRadius
            color: root.tile
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.06)
            ListView {
                id: otherList
                anchors.fill: parent
                anchors.margins: 8
                clip: true
                interactive: contentHeight > height
                boundsBehavior: Flickable.StopAtBounds
                spacing: 2
                model: root.others
                delegate: Item {
                    id: row
                    required property var modelData
                    objectName: "sysOtherRow"
                    readonly property bool job: Island.template(modelData) === "progress"
                    readonly property string figure: job && modelData.progress >= 0 ? Math.round(modelData.progress * 100) + "%"
                                                   : modelData.value || ""
                    width: ListView.view.width
                    height: 22
                    Rectangle { // hover / press
                        anchors.fill: parent
                        radius: 7
                        color: "#ffffff"
                        opacity: rowTap.pressed ? 0.12 : rowHover.hovered && !!row.modelData.openApp ? 0.06 : 0
                    }
                    CardIcon {
                        id: rowIcon
                        x: 4
                        anchors.verticalCenter: parent.verticalCenter
                        icon: row.modelData.icon || ""
                        size: 14
                        glyphScale: 1
                    }
                    Text {
                        anchors.left: rowIcon.right
                        anchors.leftMargin: 6
                        anchors.right: rowFigure.left
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        text: root.rowName(row.modelData)
                        textFormat: Text.PlainText
                        color: "#d1d1d6"
                        font.pixelSize: Theme.fontSmall
                        elide: Text.ElideRight
                    }
                    Text {
                        id: rowFigure
                        anchors.right: parent.right
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, row.width * 0.55)
                        horizontalAlignment: Text.AlignRight
                        text: row.figure
                        textFormat: Text.PlainText
                        color: row.modelData.urgency >= 2 ? Theme.warning : "#ffffff"
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.Bold
                        font.features: { "tnum": 1 }
                        elide: Text.ElideLeft
                    }
                    Rectangle { // a running job: how far along, a hairline under the row
                        visible: row.job && row.modelData.progress >= 0
                        anchors.left: rowIcon.left
                        anchors.bottom: parent.bottom
                        width: (row.width - 8) * Math.max(0, Math.min(1, row.modelData.progress || 0))
                        height: 2
                        radius: 1
                        color: root.accent
                    }
                    HoverHandler { id: rowHover; cursorShape: row.modelData.openApp ? Qt.PointingHandCursor : Qt.ArrowCursor }
                    TapHandler { id: rowTap; onTapped: if (root.hub && row.modelData.openApp) root.hub.openApp(row.modelData.id) }
                }
            }
        }
    }

    // a metric tile: dot + name (+ meta at the right), the big figure with its unit, a grey line, a standing bar
    component Metric: Rectangle {
        id: m
        property string label
        property color dot
        property string meta
        property string number
        property string unit
        property string line
        property color lineColor: root.muted
        property string footLabel
        property string footValue
        property color footColor: "#ffffff"
        property real level: -1
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 1
        Layout.minimumWidth: 0
        radius: Island.style.cardRadius
        color: root.tile
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.06)
        Item {
            id: body
            anchors.fill: parent
            anchors.margins: 11
            readonly property real textW: width - bar.width - 8
            // rows by baseline, not by the font's box: CJK fallback fonts stand taller than the Latin one
            Row {
                id: head
                height: 16
                spacing: 6
                Rectangle { anchors.verticalCenter: parent.verticalCenter; width: 7; height: 7; radius: 3.5; color: m.dot }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: m.label
                    color: "#d1d1d6"
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.Medium
                }
            }
            Text {
                anchors.right: bar.left
                anchors.rightMargin: 6
                anchors.verticalCenter: head.verticalCenter
                width: Math.max(0, body.textW - head.width - 6)
                horizontalAlignment: Text.AlignRight
                text: m.meta
                textFormat: Text.PlainText
                color: root.muted
                font.pixelSize: Theme.fontSmall
                font.features: { "tnum": 1 }
                elide: Text.ElideLeft
            }
            Item { // the figure and its unit on one baseline, y 46
                id: figure
                width: body.textW
                height: 50
                Text {
                    id: num
                    y: 46 - baselineOffset
                    width: Math.min(implicitWidth, parent.width - (unitText.visible ? unitText.implicitWidth + 2 : 0))
                    text: m.number
                    color: m.number === "–" ? root.muted : "#ffffff"
                    font.pixelSize: Theme.fontDisplay + 4
                    font.weight: Font.Bold
                    font.features: { "tnum": 1 }
                    elide: Text.ElideRight
                }
                Text {
                    id: unitText
                    visible: m.unit !== ""
                    anchors.left: num.right
                    anchors.leftMargin: 2
                    anchors.baseline: num.baseline
                    text: m.unit
                    color: "#d1d1d6"
                    font.pixelSize: Theme.fontLarge
                    font.weight: Font.DemiBold
                }
            }
            Text {
                id: lineText
                y: 50
                height: 15
                lineHeightMode: Text.FixedHeight
                lineHeight: 15
                verticalAlignment: Text.AlignVCenter
                width: body.textW
                text: m.line
                textFormat: Text.PlainText
                color: m.lineColor
                font.pixelSize: Theme.fontSmall
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
            Item { // the foot: a label at the left and its value at the right, as 岛仔's 逻辑处理器 12 / 可用 2.0 GB
                visible: m.footLabel !== ""
                anchors.bottom: parent.bottom
                width: body.textW
                height: 15
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(0, parent.width - footValue.implicitWidth - 6)
                    text: m.footLabel
                    color: "#d1d1d6"
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                }
                Text {
                    id: footValue
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, parent.width * 0.6)
                    horizontalAlignment: Text.AlignRight
                    text: m.footValue
                    textFormat: Text.PlainText
                    color: m.footColor
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.Bold
                    font.features: { "tnum": 1 }
                    elide: Text.ElideLeft
                }
            }
            Rectangle { // the level, standing at the tile's right as 岛仔's cell column
                id: bar
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 14
                radius: 5
                color: Qt.rgba(m.dot.r, m.dot.g, m.dot.b, 0.12)
                border.width: 1
                border.color: Qt.rgba(m.dot.r, m.dot.g, m.dot.b, 0.35)
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 2
                    height: m.level > 0 ? Math.max(4, (parent.height - 4) * Math.min(1, m.level)) : 0
                    radius: 3
                    color: m.dot
                    Behavior on height { enabled: !Theme.reducedMotion; NumberAnimation { duration: Theme.durBase; easing.type: Easing.OutCubic } }
                }
            }
        }
    }

    // one row of the CPU / memory pair: dot + name and the figure on one line, the meta grey, a level line
    component PairRow: Item {
        id: pr
        property string label
        property color dot
        property real value: -1
        property string meta
        readonly property bool known: value >= 0
        width: parent ? parent.width : 0
        height: 41
        Row {
            id: prHead
            anchors.verticalCenter: prFig.verticalCenter
            spacing: 5
            Rectangle { anchors.verticalCenter: parent.verticalCenter; width: 7; height: 7; radius: 3.5; color: pr.dot }
            Text { text: pr.label; color: "#d1d1d6"; font.pixelSize: Theme.fontSmall; font.weight: Font.Medium }
        }
        Text {
            id: prFig
            anchors.right: parent.right
            width: Math.min(implicitWidth, pr.width - prHead.width - 6)
            horizontalAlignment: Text.AlignRight
            text: pr.known ? Math.round(pr.value) + "%" : "–"
            color: pr.known ? "#ffffff" : root.muted
            font.pixelSize: Theme.fontTitle
            font.weight: Font.Bold
            font.features: { "tnum": 1 }
            fontSizeMode: Text.HorizontalFit // "100%" shrinks before it elides
            minimumPixelSize: Theme.fontBody
            elide: Text.ElideRight
        }
        Rectangle { // the level
            id: prTrack
            anchors.top: prFig.bottom
            anchors.topMargin: 1
            width: parent.width
            height: 4
            radius: 2
            color: Qt.rgba(pr.dot.r, pr.dot.g, pr.dot.b, 0.18)
            Rectangle {
                width: pr.known ? Math.max(4, parent.width * Math.min(1, pr.value / 100)) : 0
                height: parent.height
                radius: 2
                color: pr.value >= 90 ? Theme.warning : pr.dot
            }
        }
        Text {
            anchors.top: prTrack.bottom
            anchors.topMargin: 2
            width: parent.width
            text: pr.meta
            textFormat: Text.PlainText
            color: root.muted
            font.pixelSize: 10
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }

    // one speed line: arrow and figure, the download large
    component Speed: Row {
        id: sp
        property string glyph
        property color ink
        property string value
        property bool big
        width: parent ? parent.width : 0
        spacing: 4
        Icon { anchors.verticalCenter: parent.verticalCenter; name: sp.glyph; size: sp.big ? 15 : 12; strokeWidth: 2.8; color: sp.ink }
        Text {
            width: sp.width - (sp.big ? 15 : 12) - sp.spacing
            text: sp.value !== "" ? sp.value : "–"
            textFormat: Text.PlainText
            color: sp.value !== "" ? "#ffffff" : root.muted
            font.pixelSize: sp.big ? Theme.fontTitle + 1 : Theme.fontBody
            font.weight: sp.big ? Font.Bold : Font.DemiBold
            fontSizeMode: Text.HorizontalFit // "1023.9 MB/s" shrinks before it elides
            minimumPixelSize: Theme.fontBody
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
