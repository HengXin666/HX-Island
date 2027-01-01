// StatPage: a progress or stat card (HX-Hako backup, HX-webx services, ...): header with the big value, a thin bar
// with the percentage, the actions as labels.
// The system performance card (provider top: detail.cpu / mem / memText) and the network card (provider net:
// detail.down / up) draw 岛仔's 系统性能 overview 1:1 (daozai src/performance_ui.rs:985 performance_overview):
// three cards CPU / 显卡 / 内存, two strips 磁盘 / 网络, the 程序 table. Values HX-Island has no source for show
// 岛仔's own "—" / 「正在统计…」.
//   StatPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import HxUi

import "island.js" as Island

Item {
    id: root
    property var card
    property QtObject hub
    readonly property var d: (card && card.detail) || ({})
    readonly property bool perf: !!card && card.provider === "top" && d.cpu !== undefined
    readonly property bool net: !!card && card.provider === "net" && d.down !== undefined
    readonly property bool dz: perf || net
    readonly property bool hasProgress: !!card && card.progress >= 0 && !dz

    // page contract (ROUTE.md / BASELINE §2)
    readonly property real pageWidth: 419
    readonly property real pageHeight: dz ? dzPAGE_H : generic.implicitHeight
    readonly property string pageTitle: dz ? "系统" : ""
    readonly property string pageTitleAccent: dz ? "性能" : ""
    readonly property color pageTitleAccentColor: dzCPU
    readonly property var headerActions: []
    width: pageWidth
    implicitHeight: pageHeight

    // daozai src/performance_ui.rs:21-60
    readonly property color dzCPU: "#63dacf"     // :21 CPU_COLOR
    readonly property color dzGPU: "#ab9cf5"     // :22 GPU
    readonly property color dzRAM: "#e9bd75"     // :23 RAM
    readonly property color dzNET: "#6eb2fa"     // :24 NET
    readonly property color dzDISK: "#f092aa"    // :25 DISK
    readonly property color dzINK: "#ecf0f4"     // :26 INK
    readonly property color dzMUTED: "#969ea8"   // :27 MUTED
    readonly property color dzFAINT: "#626872"   // :28 FAINT
    readonly property color dzGRID: "#2c3037"    // :29 GRID
    readonly property color dzSURFACE: "#181a1e" // :30 SURFACE
    readonly property real dzPAGE_H: 360  // :39 PAGE_H
    readonly property real dzLEFT: 37     // :41
    readonly property real dzRIGHT: 381   // :42
    readonly property real dzCARD_GAP: 7  // :44
    readonly property real dzTOP_Y: 36    // :45
    readonly property real dzTOP_H: 134   // :46
    readonly property real dzIO_Y: dzTOP_Y + dzTOP_H + dzCARD_GAP // :47
    readonly property real dzIO_H: 46     // :48
    readonly property real dzAPP_Y: dzIO_Y + dzIO_H + dzCARD_GAP  // :49
    readonly property real dzAPP_H: 114   // :50
    readonly property real dzTOP_W: (dzRIGHT - dzLEFT - dzCARD_GAP * 2) / 3 // :78 top_card
    readonly property real dzIO_W: (dzRIGHT - dzLEFT - dzCARD_GAP) / 2       // :82 io_card

    function mix(a, b, k) { return Qt.rgba(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1) }
    function alpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }
    function num(v) { return v !== undefined && v !== null && v >= 0 ? Number(v) : -1 }

    // one minute of readings for the sparklines / peak (岛仔 keeps a 60 s ring buffer; :608 peak, :620 runs)
    property var histCpu: []
    property var histMem: []
    property var histNet: []
    function push(arr, v) { const a = arr.slice(-59); a.push(v); return a }
    onDChanged: {
        if (perf) { histCpu = push(histCpu, num(d.cpu)); histMem = push(histMem, num(d.mem)) }
        if (net) histNet = push(histNet, 1)
    }
    function peak(arr) { let p = -1; for (const v of arr) p = Math.max(p, v); return p }

    // overview card frame — :1124 overview_card_frame (fill SURFACE r11, vertical tint, 1 px colour stroke)
    component Frame: Rectangle {
        id: fr
        property color accent
        property alias hovered: hh.hovered
        radius: 11
        color: hh.hovered ? root.mix(root.dzSURFACE, "#24272d", 0.8) : root.dzSURFACE
        border.width: 1
        border.color: root.alpha(accent, hh.hovered ? 0.57 : 0.12)
        Rectangle {
            anchors.fill: parent; radius: parent.radius
            gradient: Gradient {
                GradientStop { position: 0; color: root.alpha(fr.accent, 0) }
                GradientStop { position: 1; color: root.alpha(fr.accent, fr.hovered ? 0.065 : 0.035) }
            }
        }
        HoverHandler { id: hh; cursorShape: Qt.PointingHandCursor }
    }
    // the dot + label row at y+15 (:1020-1024)
    component Head: Item {
        property color accent
        property string label
        property string note
        property bool hover
        property real cy: 15
        anchors.fill: parent
        Rectangle { x: 12 - 2.4; y: parent.cy - 2.4; width: 4.8; height: 4.8; radius: 2.4; color: parent.accent }
        Text { x: 19; y: parent.cy - height / 2; text: parent.label; font.pixelSize: 10; color: parent.hover ? root.dzINK : root.dzMUTED }
        Text { anchors.right: parent.right; anchors.rightMargin: 10; y: parent.cy - height / 2; text: parent.note
            font.pointSize: 8.5 * 0.75; color: root.dzFAINT }
    }
    // sparkline (:647 plot): a 1.1 px line with a faint fill under it
    component Spark: Canvas {
        id: sp
        property var values: []
        property real max: 100
        property color accent
        property real lineAlpha: 1
        property real fillAlpha: 0.22
        onValuesChanged: requestPaint()
        onPaint: {
            const g = getContext("2d"); g.reset()
            const v = values.filter(x => x >= 0); if (v.length < 2) return
            const n = 60, step = width / (n - 1), off = n - v.length
            g.beginPath()
            for (let i = 0; i < v.length; ++i) { const x = (off + i) * step, y = height - height * Math.min(1, v[i] / max); i ? g.lineTo(x, y) : g.moveTo(x, y) }
            g.strokeStyle = root.alpha(accent, lineAlpha); g.lineWidth = 1.1; g.stroke()
            g.lineTo((off + v.length - 1) * step, height); g.lineTo(off * step, height); g.closePath()
            g.fillStyle = root.alpha(accent, fillAlpha * lineAlpha); g.fill()
        }
    }
    // reading column (:358 tank): glass tube 19×65, level filled from the bottom
    component Tank: Rectangle {
        id: tank
        property real value: -1
        property color accent
        width: 19; height: 65; radius: 5
        color: root.alpha(accent, 0.06)
        border.width: 1; border.color: root.alpha(accent, 0.35)
        Rectangle {
            id: tankFill
            visible: parent.value > 0
            anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter; anchors.bottomMargin: 1
            width: parent.width - 2; radius: 4
            height: Math.max(3, (parent.height - 2) * Math.min(1, parent.value / 100))
            color: root.alpha(parent.accent, 0.38)
            Rectangle { width: parent.width; height: 1.4; color: tank.accent }
            Behavior on height { NumberAnimation { duration: 450; easing.type: Easing.OutCubic } }
        }
    }
    // bottom strip (:383 glass_bar): rounded glass track with the filled share
    component Strip: Rectangle {
        property real share: 0
        property color accent
        height: 16; radius: 5
        color: root.alpha(accent, 0.05)
        border.width: 1; border.color: root.alpha(accent, 0.22)
        Rectangle { visible: parent.share > 0; x: 1; y: 1; height: parent.height - 2; radius: 4
            width: (parent.width - 2) * Math.min(1, parent.share); color: root.alpha(parent.accent, 0.45) }
    }

    // ---------- 系统性能 overview ----------
    Item {
        id: overview
        visible: root.dz
        width: root.pageWidth; height: root.dzPAGE_H

        Repeater {
            model: [
                { label: "CPU", color: root.dzCPU, value: root.num(root.d.cpu), hist: root.histCpu, sub: root.d.cpuText || "",
                  row: "逻辑处理器", amount: root.d.cores > 0 ? String(root.d.cores) : "—", share: root.num(root.d.cpu) / 100 },
                { label: "显卡", color: root.dzGPU, value: root.num(root.d.gpu), hist: [], sub: root.d.gpuName || "",
                  row: "共享显存", amount: root.d.vramText || "—", share: 0 },
                { label: "内存", color: root.dzRAM, value: root.num(root.d.mem), hist: root.histMem, sub: root.d.memText || "",
                  row: "可用", amount: root.d.memFreeText || "—", share: root.num(root.d.mem) / 100 }
            ]
            delegate: Frame {
                id: tc
                accent: modelData.color
                x: root.dzLEFT + index * (root.dzTOP_W + root.dzCARD_GAP); y: root.dzTOP_Y
                width: root.dzTOP_W; height: root.dzTOP_H
                readonly property real pk: root.peak(modelData.hist)
                Head { accent: modelData.color; label: modelData.label; hover: tc.hovered
                       note: tc.pk >= 0 ? "峰值 " + Math.round(tc.pk) + "%" : "" }
                // the number at baseline y+54, 26 Bold; "%" 11 Semibold MUTED after it (:1030-1035)
                Text { id: big; x: 11; y: 54 - baselineOffset; font.pixelSize: 26; font.weight: Font.Bold
                       text: modelData.value >= 0 ? String(Math.round(modelData.value)) : "—"
                       color: modelData.value >= 0 ? root.dzINK : root.dzFAINT; font.features: { "tnum": 1 } }
                Text { visible: modelData.value >= 0; x: big.x + big.implicitWidth + 1.5; y: 54 - baselineOffset
                       text: "%"; font.pixelSize: 11; font.weight: Font.DemiBold; color: root.dzMUTED }
                Text { x: 11; y: 69 - baselineOffset; width: tc.width - (index === 0 ? 43 : 50); elide: Text.ElideRight
                       text: modelData.sub; font.pointSize: 9.5 * 0.75; color: root.dzMUTED }
                Spark { x: 10; y: 74; width: tc.width - 50; height: 16; values: modelData.hist; accent: modelData.color }
                Tank { x: tc.width - 29; y: 25; value: modelData.value; accent: modelData.color }
                Text { x: 11; y: 104 - baselineOffset; text: modelData.row; font.pointSize: 8.5 * 0.75; color: root.dzMUTED }
                Text { anchors.right: parent.right; anchors.rightMargin: 10; y: 104 - baselineOffset; width: Math.min(implicitWidth, tc.width - 60)
                       elide: Text.ElideRight; text: modelData.amount; font.pointSize: 8.5 * 0.75; font.weight: Font.Bold; color: root.dzINK }
                Strip { x: 10; y: 109; width: tc.width - 20; accent: modelData.color; share: Math.max(0, modelData.share) }
            }
        }

        // 磁盘 / 网络 strips (:1056-1080)
        Repeater {
            model: [
                { label: "磁盘", color: root.dzDISK, labels: ["读", "写"], values: [root.d.diskRead || "", root.d.diskWrite || ""], note: root.d.diskActive >= 0 ? "活动 " + Math.round(root.d.diskActive) + "%" : "" },
                { label: "网络", color: root.dzNET, labels: ["↓", "↑"], values: [root.d.down || "", root.d.up || ""], note: root.d.linkText || "" }
            ]
            delegate: Frame {
                id: io
                accent: modelData.color
                x: root.dzLEFT + index * (root.dzIO_W + root.dzCARD_GAP); y: root.dzIO_Y
                width: root.dzIO_W; height: root.dzIO_H
                clip: true
                Spark { x: 1; y: 18; width: io.width - 2; height: io.height - 19; accent: modelData.color
                        values: []; lineAlpha: 0.35; fillAlpha: 0.12 }
                Head { accent: modelData.color; label: modelData.label; note: modelData.note; hover: io.hovered; cy: 14 }
                Repeater {
                    model: 2
                    delegate: Row {
                        x: 11 + index * (io.width - 18) / 2; y: 36 - lab.baselineOffset
                        spacing: 5
                        Text { id: lab; text: io.lbl(index); font.pointSize: 9.5 * 0.75; font.weight: Font.Bold
                               color: index === 0 ? io.accent : root.mix(io.accent, root.dzINK, 0.5) } // :116 secondary
                        Text { y: lab.baselineOffset - baselineOffset; text: io.val(index) || "—"; font.pixelSize: 11; font.weight: Font.Bold
                               color: io.val(index) ? root.dzINK : root.dzFAINT; font.features: { "tnum": 1 } }
                    }
                }
                function lbl(k) { return modelData.labels[k] }
                function val(k) { return modelData.values[k] }
            }
        }

        // 程序 table (:1084 programs_table): two columns, top 4 each
        Rectangle {
            id: apps
            x: root.dzLEFT; y: root.dzAPP_Y; width: root.dzRIGHT - root.dzLEFT; height: root.dzAPP_H
            radius: 11; color: root.dzSURFACE
            border.width: 1; border.color: root.alpha(root.dzINK, 0.06)
            readonly property real half: (width - 1) / 2
            Rectangle { x: apps.half; y: 12; width: 0.8; height: apps.height - 24; color: root.dzGRID }
            Repeater {
                model: [
                    { title: "CPU 最高", color: root.dzCPU, list: root.d.byCpu || [] },
                    { title: "内存最多", color: root.dzRAM, list: root.d.byMemory || [] }
                ]
                delegate: Item {
                    id: colm
                    x: index * (apps.half + 1) + 10; y: 0; width: apps.half - 20; height: apps.height
                    readonly property color accent: modelData.color
                    readonly property real topAmt: modelData.list.length ? Math.max(0.001, modelData.list[0].amount || 0) : 1
                    Rectangle { x: 0; y: 13 - 2.4; width: 4.8; height: 4.8; radius: 2.4; color: modelData.color }
                    Text { x: 9; y: 13 - height / 2; text: modelData.title; font.pixelSize: 9; color: root.dzMUTED }
                    Text { visible: modelData.list.length === 0; x: 0; y: 44 - baselineOffset; text: "正在统计…"
                           font.pointSize: 9.5 * 0.75; color: root.dzFAINT }
                    Repeater {
                        model: modelData.list.slice(0, 4)
                        delegate: Item {
                            id: prow
                            readonly property real k: 1 - index * 0.16
                            y: 24 + index * 21; width: colm.width; height: 18
                            Rectangle { x: -3; width: (colm.width + 6) * Math.max(0.04, Math.min(1, (modelData.amount || 0) / colm.topAmt)); height: 18; radius: 5
                                gradient: Gradient { orientation: Gradient.Horizontal
                                    GradientStop { position: 0; color: root.alpha(colm.accent, 0.05 * prow.k) }
                                    GradientStop { position: 1; color: root.alpha(colm.accent, 0.20 * prow.k) } } }
                            Text { x: 18; y: 13 - baselineOffset; width: colm.width - 24 - amt.implicitWidth; elide: Text.ElideRight
                                   text: modelData.name || ""; font.pointSize: 9.5 * 0.75; color: root.dzINK }
                            Text { id: amt; anchors.right: parent.right; y: 13 - baselineOffset; text: modelData.text || ""
                                   font.pointSize: 9.5 * 0.75; font.weight: Font.Bold; color: root.dzINK }
                        }
                    }
                }
            }
        }
    }

    // ---------- every other stat / progress card ----------
    ColumnLayout {
        id: generic
        visible: !root.dz
        width: root.pageWidth
        spacing: Theme.space3
        PageHeader {
            Layout.fillWidth: true
            icon: root.card ? Island.glyph(root.card) : ""
            tint: root.card && root.card.urgency >= 2 ? Theme.warning : "#ffffff"
            title: root.card ? root.card.title || "" : ""
            subtitle: root.card ? root.card.subtitle || "" : ""
            trailing: !root.card ? "" : root.card.kind === "progress" && root.hasProgress ? Math.round(root.card.progress * 100) + "%"
                    : root.card.value || ""
        }
        LiveProgress {
            Layout.fillWidth: true
            visible: root.hasProgress
            implicitHeight: 5
            progress: root.hasProgress ? root.card.progress : 0
            color: root.card && root.card.kind === "progress" ? Theme.brand : "#ffffff"
        }
        ActionBar {
            Layout.fillWidth: true
            actions: root.card ? root.card.actions || [] : []
            openLabel: root.card && root.card.openApp ? "打开" : ""
            onTriggered: id => root.hub.activate(root.card.id, id)
            onOpenRequested: root.hub.openApp(root.card.id)
        }
    }
}
