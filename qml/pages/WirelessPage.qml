// WirelessPage: 岛仔's 无线设备 page (daozai src/bluetooth_ui.rs:455 page_wireless). Battery rings
// centred with the device icon inside, the percentage under each in the battery colour, the name dim; a track ring
// with a thin link-blue line and 「已连接」 for a device that reports no battery (+ the 2.4G chip for a receiver);
// one device → 岛仔's detail layout (wireless_detail, bluetooth_ui.rs:513); 岛仔's own empty state otherwise.
// The list is the wireless provider's (BlueZ + UPower, read-only): connected first, then 历史设备 (paired, not
// connected) drawn faded as 岛仔 draws a device that is not connected (c.faded(0.4), icon DIM); up to six on one
// page, more → four a page with 岛仔's ‹ n / N › pager; the pages are a real list, so the wheel over them steps
// through them before it turns the island's page (DzWheelPager, #132); a click opens a device's detail, a click on it
// goes back.
//   WirelessPage { card: activity }
//   card.detail.devices: [{id, name, battery (0-100, -1 / null unknown), charging (bool or undefined), kind, source,
//                          connected (absent = true), receiver, lastSeen (ms, 0 unknown)}]
//   kind: headset | earbuds | keyboard | mouse | gamepad | receiver | other (receiver = 2.4G dongle)
import QtQuick
import QtQuick.Shapes

// "dzwheel.js", not "../": pages/ is flattened into the IslandUi module (CMakeLists QT_RESOURCE_ALIAS), so "../"
// pointed outside it in the AppImage (a black 无线设备 page, #174); qml/pages/dzwheel.js links ../dzwheel.js for the source tree
import "dzwheel.js" as W

Item {
    id: root
    objectName: "wirelessPage"
    property var card
    readonly property var devices: (card && card.detail && card.detail.devices) || []
    // daozai src/bluetooth_ui.rs:472-475: all on one page up to six, else four a page
    readonly property int perPage: devices.length <= 6 ? devices.length : 4
    readonly property int pages: perPage ? Math.ceil(devices.length / perPage) : 1
    readonly property int pageAt: Math.max(0, Math.min(pages - 1, Math.round(deck.contentY / pageHeight)))
    readonly property bool compact: perPage > 4
    // wireless_focus: the device whose detail is open (bluetooth_ui.rs:460)
    property string focusId: ""
    readonly property var focused: focusId ? (devices.find(d => (d.id || d.name) === focusId) || null) : null
    readonly property var detailDev: devices.length === 1 ? devices[0] : focused

    readonly property real pageWidth: 419            // page contract
    readonly property real pageHeight: 194           // daozai src/app.rs:3370 (BLUETOOTH_PAGE)
    readonly property string pageTitle: devices.length > 1 && focused ? "‹ 无线" : "无线"
    readonly property string pageTitleAccent: "设备"
    readonly property color pageTitleAccentColor: dzCYAN
    readonly property var headerActions: []

    readonly property color dzWHITE: "#ffffff"
    readonly property color dzGRAY: "#b2b2ba"   // daozai src/theme.rs:27 GRAY
    readonly property color dzDIM: "#8e8e99"    // daozai src/theme.rs:28 DIM
    readonly property color dzTRACK: "#242427"  // daozai src/theme.rs:31 TRACK
    readonly property color dzCYAN: "#66dbff"   // daozai src/theme.rs:20 CYAN
    readonly property color dzGREEN: "#30d158"  // daozai src/theme.rs:22
    readonly property color dzYELLOW: "#ffc43d" // daozai src/theme.rs:35
    readonly property color dzORANGE: "#ff8a3d" // daozai src/theme.rs:37
    readonly property color dzRED: "#f23046"    // daozai src/theme.rs:13
    readonly property color dzLINK: "#0a84ff"   // daozai src/theme.rs:17
    // overview geometry, non-compact — daozai src/bluetooth_ui.rs:477
    // (compact: more than four on the page — the same line's first tuple)
    readonly property real dzRING_R: compact ? 23 : 29
    readonly property real dzRING_W: compact ? 3.5 : 4
    readonly property real dzICON: compact ? 19 : 24
    readonly property real dzPCT: compact ? 13 : 15
    readonly property real dzNAME: compact ? 9.5 : 10
    readonly property real dzCOL_W: compact ? 64 : 82
    readonly property real dzGAP: compact ? 4 : 12
    readonly property real dzRING_Y: compact ? 78 : 80
    readonly property real dzPCT_Y: compact ? 118 : 127  // centre line
    readonly property real dzNAME_Y: compact ? 136 : 146 // centre line
    // detail geometry — daozai src/bluetooth_ui.rs:521-526
    readonly property real dzDETAIL_CX: 112
    readonly property real dzDETAIL_CY: 100
    readonly property real dzDETAIL_R: 50
    readonly property real dzDETAIL_W: 6
    readonly property real dzDETAIL_ICON: 38
    readonly property real dzDETAIL_X: 190

    width: pageWidth
    height: pageHeight

    // daozai src/bluetooth_ui.rs level_color: >= 50 green, 20-49 yellow, 10-19 orange, below 10 red
    function tone(p) { return p >= 50 ? dzGREEN : p >= 20 ? dzYELLOW : p >= 10 ? dzORANGE : dzRED }
    function on(dev) { return !!dev && dev.connected !== false }
    function hasBattery(dev) { return on(dev) && dev.battery !== undefined && dev.battery !== null && dev.battery >= 0 }
    function ink(dev) { return hasBattery(dev) ? tone(dev.battery) : on(dev) ? dzLINK : dzDIM }
    function label(dev) { return hasBattery(dev) ? Math.round(dev.battery) + "%" : on(dev) ? "已连接" : "历史设备" }
    function chip(dev) { return on(dev) && (dev.kind === "receiver" || dev.receiver === true) && !hasBattery(dev) }
    // daozai src/bluetooth_ui.rs:252 duration_text
    function ago(ms) {
        const secs = Math.max(0, Math.floor((Date.now() - ms) / 1000))
        const m = Math.floor(secs / 60), h = Math.floor(secs / 3600), d = Math.floor(secs / 86400)
        return secs < 60 ? secs + " 秒" : h === 0 ? m + " 分钟" : d === 0 ? (m % 60 ? h + " 小时 " + (m % 60) + " 分钟" : h + " 小时") : d + " 天"
    }
    function note(dev) {
        if (!on(dev))
            return dev.lastSeen > 0 ? "历史设备 · " + ago(dev.lastSeen) + "前连接过" : "历史设备 · 已配对，未连接"
        if (chip(dev))
            return "2.4G 接收器 · 电量未知"
        return (dev.receiver ? "2.4G 接收器" : dev.source || "蓝牙") + (hasBattery(dev) ? "" : " · 设备没有提供电量")
    }

    // ring + icon + 2.4G chip — daozai src/bluetooth_ui.rs:118 ring()
    component Ring: Item {
        id: ring
        property var dev
        property real r
        property real w
        property real icon
        readonly property bool battery: root.hasBattery(dev)
        readonly property real rr: r - w / 2
        readonly property bool chip: root.chip(dev) && r >= 15
        width: 2 * r + 4; height: 2 * r + 4
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeColor: root.dzTRACK; strokeWidth: ring.w; fillColor: "transparent"
                PathAngleArc { centerX: ring.width / 2; centerY: ring.height / 2; radiusX: ring.rr; radiusY: ring.rr; startAngle: 0; sweepAngle: 360 } }
            ShapePath { // linked without battery: a thin blue line on the track's centre (bluetooth_ui.rs:140)
                strokeColor: !ring.battery && !root.on(ring.dev) ? "transparent" : ring.battery ? root.ink(ring.dev) : Qt.rgba(10 / 255, 132 / 255, 1, 0.9)
                strokeWidth: ring.battery ? ring.w : ring.w * 0.5
                fillColor: "transparent"; capStyle: ShapePath.RoundCap
                PathAngleArc { centerX: ring.width / 2; centerY: ring.height / 2; radiusX: ring.rr; radiusY: ring.rr; startAngle: -90
                    sweepAngle: ring.battery ? 3.6 * Math.max(0.5, ring.dev.battery) : 360 } }
        }
        DeviceIcon {
            kind: ring.dev.receiver && ring.dev.kind === "other" ? "receiver" : (ring.dev.kind || "other")
            tint: root.on(ring.dev) ? "#ffffff" : root.dzDIM // bluetooth_ui.rs:194
            size: ring.icon
            x: ring.width / 2 - size / 2
            y: ring.height / 2 - size / 2 + (ring.chip ? -ring.r * 0.08 : 0)
        }
        Rectangle { // 2.4G chip — bluetooth_ui.rs:199-205
            id: chipBox
            visible: ring.chip
            readonly property real k: ring.r > 35 ? 1.4 : 1
            width: 28 * k + 4; height: 14 * k + 4; radius: height / 2
            x: ring.width / 2 - width / 2
            y: ring.height / 2 + ring.r - 7 * k + ring.r * 0.08 - height / 2 // centre = cy + r - h/2 + 0.08r
            color: "#000000"
            Rectangle {
                anchors.centerIn: parent; width: 28 * chipBox.k; height: 14 * chipBox.k; radius: height / 2; color: root.dzLINK
                Text { anchors.centerIn: parent; text: "2.4G"; color: root.dzWHITE; font.pointSize: 9 * chipBox.k * 0.75; font.weight: Font.Bold }
            }
        }
    }

    // 岛仔 device_icon (extras.rs): white line glyphs on a size×size box
    component DeviceIcon: Canvas {
        id: ic
        property string kind
        property real size: 24
        property color tint: "#ffffff"
        width: size; height: size
        onKindChanged: requestPaint()
        onTintChanged: requestPaint()
        onPaint: {
            const g = getContext("2d"); const s = size; g.reset()
            g.strokeStyle = tint; g.fillStyle = tint; g.lineWidth = Math.max(1.6, s * 0.085); g.lineCap = "round"; g.lineJoin = "round"
            g.beginPath()
            if (kind === "headset" || kind === "earbuds") {
                g.arc(s / 2, s * 0.55, s * 0.32, Math.PI * 1.05, Math.PI * 1.95); g.stroke()
                g.beginPath(); g.roundedRect(s * 0.14, s * 0.5, s * 0.16, s * 0.3, s * 0.06, s * 0.06); g.fill()
                g.beginPath(); g.roundedRect(s * 0.70, s * 0.5, s * 0.16, s * 0.3, s * 0.06, s * 0.06); g.fill()
            } else if (kind === "keyboard") {
                g.roundedRect(s * 0.08, s * 0.26, s * 0.84, s * 0.48, s * 0.08, s * 0.08); g.stroke()
                for (let row = 0; row < 2; ++row) for (let c = 0; c < 5; ++c) g.fillRect(s * (0.19 + c * 0.13), s * (0.36 + row * 0.12), s * 0.07, s * 0.06)
                g.fillRect(s * 0.3, s * 0.6, s * 0.4, s * 0.06)
            } else if (kind === "mouse") {
                g.roundedRect(s * 0.3, s * 0.12, s * 0.4, s * 0.76, s * 0.2, s * 0.2); g.stroke()
                g.beginPath(); g.moveTo(s / 2, s * 0.22); g.lineTo(s / 2, s * 0.36); g.stroke()
            } else if (kind === "gamepad") {
                g.roundedRect(s * 0.08, s * 0.3, s * 0.84, s * 0.42, s * 0.2, s * 0.2); g.stroke()
                g.beginPath(); g.moveTo(s * 0.24, s * 0.51); g.lineTo(s * 0.38, s * 0.51); g.moveTo(s * 0.31, s * 0.44); g.lineTo(s * 0.31, s * 0.58); g.stroke()
                g.beginPath(); g.arc(s * 0.68, s * 0.47, s * 0.04, 0, 2 * Math.PI); g.arc(s * 0.76, s * 0.56, s * 0.04, 0, 2 * Math.PI); g.fill()
            } else if (kind === "receiver") { // 2.4G dongle: a filled body with a white window (device-status.webp right)
                g.roundedRect(s * 0.12, s * 0.3, s * 0.76, s * 0.4, s * 0.06, s * 0.06); g.fill()
                g.fillStyle = "#000000"; g.fillRect(s * 0.56, s * 0.4, s * 0.2, s * 0.2)
            } else { // other: bluetooth rune
                g.moveTo(s * 0.32, s * 0.32); g.lineTo(s * 0.68, s * 0.66); g.lineTo(s * 0.5, s * 0.84); g.lineTo(s * 0.5, s * 0.16)
                g.lineTo(s * 0.68, s * 0.34); g.lineTo(s * 0.32, s * 0.68); g.stroke()
            }
        }
    }

    // empty: daozai src/bluetooth_ui.rs:467-470 (icon 36 at 191.5,51; texts centred at y 112 / 135)
    Item {
        visible: root.devices.length === 0
        anchors.fill: parent
        DeviceIcon { kind: "other"; size: 36; x: 191.5; y: 51; opacity: 0.85 }
        Text { x: 209.5 - width / 2; y: 112 - height / 2; text: "还没有连接的设备"; color: root.dzWHITE; font.pixelSize: 13; font.weight: Font.DemiBold }
        Text { x: 209.5 - width / 2; y: 135 - height / 2; text: "连接蓝牙设备或插入支持的 2.4G 接收器"; color: root.dzDIM; font.pointSize: 10.5 * 0.75 }
    }

    // overview: two or more — daozai src/bluetooth_ui.rs:471-508; one page of columns per list item
    ListView {
        id: deck
        objectName: "wirelessDeck"
        visible: root.devices.length > 1 && !root.focused
        width: root.pageWidth; height: root.pageHeight
        clip: true
        model: root.devices.length > 1 ? root.pages : 0
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height + 0.5
        property real startY: 0
        function show(p) { snap.to = p * root.pageHeight; snap.restart() }
        onMovementStarted: { snap.stop(); startY = contentY }
        onMovementEnded: show(W.snapTarget(contentY, startY, root.pageHeight, Math.max(0, contentHeight - height)) / root.pageHeight)
        NumberAnimation on contentY { id: snap; running: false; duration: 180; easing.type: Easing.OutCubic }
        delegate: Item {
            id: sheet
            required property int index
            readonly property var shown: root.devices.slice(index * root.perPage, index * root.perPage + root.perPage)
            width: root.pageWidth; height: root.pageHeight
            Repeater {
                model: sheet.shown
                delegate: Item {
                    id: col
                    opacity: root.on(modelData) ? 1 : 0.4 // c.faded(0.4)
                    readonly property real count: sheet.shown.length
                    readonly property real colW: Math.min(root.dzCOL_W, (root.pageWidth - 72 - (count - 1) * root.dzGAP) / count)
                    readonly property real start: (root.pageWidth - (count * colW + (count - 1) * root.dzGAP)) / 2
                    x: start + index * (colW + root.dzGAP); y: 0; width: colW; height: root.pageHeight
                    Ring { dev: modelData; r: root.dzRING_R; w: root.dzRING_W; icon: root.dzICON
                        x: col.width / 2 - width / 2; y: root.dzRING_Y - height / 2 }
                    Text { anchors.horizontalCenter: parent.horizontalCenter; y: root.dzPCT_Y - height / 2; text: root.label(modelData)
                        color: root.ink(modelData); font.pixelSize: root.hasBattery(modelData) ? root.dzPCT : root.dzPCT * 0.87
                        font.weight: root.hasBattery(modelData) ? Font.Bold : Font.DemiBold }
                    Text { anchors.horizontalCenter: parent.horizontalCenter; y: root.dzNAME_Y - height / 2; width: col.colW - 2
                        horizontalAlignment: Text.AlignHCenter; text: modelData.name || ""; color: hov.hovered ? root.dzWHITE : root.dzDIM
                        font.pixelSize: root.dzNAME; elide: Text.ElideRight }
                    HoverHandler { id: hov; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.focusId = modelData.id || modelData.name } // bluetooth_ui.rs:507
                }
            }
        }
    }

    // pager: more than six — bluetooth_ui.rs:501-507
    Item { // its own corner only, so the list under the rest of the page is what the pointer finds
        visible: root.pages > 1 && !root.focused
        x: 280; y: 164; width: 90; height: 30
        Text { x: 322 - 280 - width / 2; y: 178 - 164 - height / 2; text: (root.pageAt + 1) + " / " + root.pages; color: root.dzGRAY; font.pointSize: 9.5 * 0.75 }
        Repeater {
            model: [{ x: 296, next: false, t: "‹" }, { x: 348, next: true, t: "›" }]
            Text {
                x: modelData.x - 280 - width / 2; y: 179 - 164 - height / 2; text: modelData.t; color: root.dzWHITE; font.pixelSize: 15; font.weight: Font.DemiBold
                MouseArea { // takes the press, so the device column under the arrow does not open too
                    anchors.fill: parent
                    onClicked: deck.show((root.pageAt + (modelData.next ? 1 : root.pages - 1)) % root.pages) }
            }
        }
    }

    // single device: detail layout — daozai src/bluetooth_ui.rs:513-570
    Item {
        id: detail
        visible: !!root.detailDev
        anchors.fill: parent
        readonly property var dev: root.detailDev || ({})
        TapHandler { // wireless-detail-back: the detail area goes back to the overview (bluetooth_ui.rs:518)
            enabled: root.devices.length > 1 && !!root.focused
            onTapped: root.focusId = ""
        }
        readonly property bool battery: root.hasBattery(dev)
        Ring { dev: parent.dev; r: root.dzDETAIL_R; w: root.dzDETAIL_W; icon: root.dzDETAIL_ICON
            x: root.dzDETAIL_CX - width / 2; y: root.dzDETAIL_CY - height / 2 }
        Text { x: root.dzDETAIL_X; y: 66 - height / 2; width: 190; elide: Text.ElideRight; text: parent.dev.name || ""
            color: root.dzWHITE; font.pixelSize: 15; font.weight: Font.Bold }
        Text { x: root.dzDETAIL_X; y: 101 - height / 2; text: root.on(parent.dev) ? root.label(parent.dev) : "未连接"; color: root.ink(parent.dev)
            font.pixelSize: parent.battery ? 34 : 26; font.weight: parent.battery ? Font.Bold : Font.DemiBold }
        Text { // charge state — bluetooth_ui.rs:557-562
            visible: parent.battery && parent.dev.charging === undefined && !parent.dev.receiver
            x: root.dzDETAIL_X; y: 126 - height / 2; text: "充电状态未知"; color: root.dzDIM; font.pointSize: 10.5 * 0.75 }
        Row {
            x: root.dzDETAIL_X; y: 140 - height / 2; spacing: 10
            Text { visible: detail.dev.charging === true; text: "充电中"; color: root.ink(detail.dev); font.pointSize: 10.5 * 0.75; font.weight: Font.DemiBold }
            Text { text: root.note(detail.dev); color: root.dzDIM; font.pointSize: 10.5 * 0.75
                   width: Math.min(implicitWidth, 419 - root.dzDETAIL_X - 14); elide: Text.ElideRight }
        }
    }
}
