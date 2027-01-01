// QuotaPage: the AI quota card (aiquota provider) drawn 1:1 as 岛仔's AI 额度 page (daozai src/quota_ui.rs:636-895,
// page_quota). Coordinates are panel coordinates (419 × 176). Account chips (three to a row, ‹ › past three) under
// the header; the chosen account below: Claude Code / Codex as concentric remaining-rings (5 小时 outside, 本周 inside,
// same-colour dark track) with one row per window (dot, name, reset time, % left); DeepSeek as its badge, the
// balance large and 充值 / 赠送 on the right. Bottom status line: when it was read. Empty state as 岛仔's.
//   QuotaPage { card: activity }
import QtQuick
import QtQuick.Shapes
import HxUi

Item {
    id: root
    objectName: "quotaPage"
    property var card
    // page contract (ROUTE.md / BASELINE §2)
    readonly property real pageWidth: 419
    readonly property real pageHeight: 176 // daozai src/app.rs:3370
    readonly property string pageTitle: "AI"
    readonly property string pageTitleAccent: "额度"
    readonly property color pageTitleAccentColor: dzSOFT_GREEN
    readonly property var headerActions: [{ "text": "刷新", "action": "quota.refresh" }] // daozai src/quota_ui.rs:642 (319,23) 10.5 dzGRAY
    width: pageWidth
    height: pageHeight

    // 岛仔 constants
    readonly property color dzSOFT_GREEN: "#76c497" // daozai src/theme.rs:21
    readonly property color dzWHITE: "#ffffff"
    readonly property color dzGRAY: "#b2b2ba"       // daozai src/theme.rs:27
    readonly property color dzDIM: "#8e8e99"        // daozai src/theme.rs:28
    readonly property color dzBTN: "#28282b"        // daozai src/theme.rs:29
    readonly property color dzBTN_HOVER: "#38383c"  // daozai src/theme.rs:30
    readonly property color dzWARN: "#ffa64d" // daozai src/quota_ui.rs:712 stale / exhausted
    readonly property color dzACCENT_VIOLET: "#8e43ff" // daozai src/quota_ui.rs:128 Codex
    readonly property color dzACCENT_ORANGE: "#ff741a" // daozai src/quota_ui.rs:128 Claude
    readonly property color dzACCENT_CYAN: "#00d5f2"          // daozai src/quota_ui.rs:128 default
    readonly property color dzDEEPSEEK_BLUE: "#4d6bfe" // daozai src/quota_ui.rs:126
    readonly property real dzCHIP_X0: 59     // daozai src/quota_ui.rs:693 x = 59 + column·99
    readonly property real dzCHIP_STEP: 99   // daozai src/quota_ui.rs:693
    readonly property real dzCHIP_Y: 30      // daozai src/quota_ui.rs:694 capsule (x,30,94,21)
    readonly property real dzCHIP_W: 94
    readonly property real dzCHIP_H: 21
    readonly property real dzRING_X: 103     // daozai src/quota_ui.rs:880 ring(c,a,snapshot,103,105,70)
    readonly property real dzRING_Y: 105
    readonly property real dzRING_SIZE: 70

    readonly property var services: (card && card.items) || []
    property string picked: ""
    readonly property int pos: {
        for (let i = 0; i < services.length; ++i)
            if (services[i].id === picked)
                return i
        return 0
    }
    readonly property var shown: services.length ? services[pos] : ({})
    readonly property int start: Math.floor(pos / 3) * 3 // daozai src/quota_ui.rs:675
    property real now: Date.now()

    Timer { interval: 30000; repeat: true; running: root.visible; onTriggered: root.now = Date.now() }
    onVisibleChanged: if (visible) now = Date.now()

    // ---- helpers -------------------------------------------------------------------------------------------
    function accentOf(s) { // daozai src/quota_ui.rs:125 accent_color (Brand); local sources by their logo key
        const p = s.provider || s.id
        if (p === "codex") return dzACCENT_VIOLET
        if (p === "claude") return dzACCENT_ORANGE
        if (p === "deepseek") return dzDEEPSEEK_BLUE
        const v = { opencode: "#8e43ff", kiro: "#8e43ff", kimi: "#287eff", glm: "#287eff", zcode: "#287eff",
                    grokbot: "#34dd91", workbuddy: "#34dd91", gemini: "#00d5f2", minimax: "#ff2b84" }[p] // quota_ui.rs accent_color
        return v || dzACCENT_CYAN
    }
    // a local source's logo (magpie's icon file, magpie's own mark, or a bundled AI logo), "" for the official ones
    readonly property var dzBundledLogos: ["antigravity", "gemini", "glm", "grokbot", "kimi", "kiro", "minimax", "opencode", "workbuddy", "zcode"]
    function logoOf(s) {
        if (!s || !s.origin) return ""
        if (s.icon) return s.icon
        return dzBundledLogos.indexOf(s.provider) >= 0 ? "assets/ai-icons/" + s.provider + ".png" : "assets/ai-icons/api-key.png"
    }
    function rgb(c) { const h = String(c); return [1, 3, 5].map(i => parseInt(h.substr(i, 2), 16) / 255) } // colours pass through JS arrays as "#rrggbb"
    function mix(a, b, t) { const x = rgb(a), y = rgb(b); return Qt.rgba(x[0] + (y[0] - x[0]) * t, x[1] + (y[1] - x[1]) * t, x[2] + (y[2] - x[2]) * t, 1) }
    function fifth(c) { const x = rgb(c); return Qt.rgba(x[0] / 5, x[1] / 5, x[2] / 5, 1) } // Color32(r/5,g/5,b/5), quota_ui.rs:694
    function colorsOf(s) { const m = accentOf(s); return [m, mix(m, "#ffffff", 0.16)] } // quota_ui.rs:131
    function brandOf(s) { return s.id === "codex" ? "openai" : s.id === "claude" ? "claude" : s.id === "deepseek" ? "deepseek" : "" }
    // remaining in percent (0..100), -1 when unknown
    function remainPct(w) { return w.reset ? 100 : w.used >= 0 ? Math.max(0, 100 - w.used * 100) : -1 }
    function rings(s) { return (s.windows || []).filter(w => remainPct(w) >= 0).slice(0, 2) }
    function label(w) { const l = w.label || ""; return l === "每周" ? "本周" : l } // 岛仔's window names
    function valueText(w) { // daozai src/quota.rs:334 value_text
        const r = remainPct(w)
        return r < 0 ? "—" : r > 0 && r < 1 ? "<1%" : Math.round(r) + "%"
    }
    function two(n) { return String(n).padStart(2, "0") }
    function resetText(w) { // daozai src/quota_ui.rs:297 reset_text
        if (w.reset)
            return "等待刷新"
        if (!(w.resetsAt > 0))
            return "重置时间未知"
        const at = new Date(w.resetsAt), n = new Date(now)
        if (w.resetsAt <= now)
            return "等待刷新"
        const hm = two(at.getHours()) + ":" + two(at.getMinutes())
        if (at.toDateString() === n.toDateString())
            return "今天 " + hm + " 重置"
        if (at.getFullYear() === n.getFullYear())
            return (at.getMonth() + 1) + "月" + at.getDate() + "日 " + hm + " 重置"
        return at.getFullYear() + "/" + (at.getMonth() + 1) + "/" + at.getDate() + " " + hm + " 重置"
    }
    function planText(p) { // daozai src/quota_ui.rs:881
        const m = { "pro": "Pro", "prolite": "Pro", "pro_lite": "Pro", "plus": "Plus", "free": "Free", "team": "Business", "business": "Business", "enterprise": "Enterprise" }
        return m[p] || p || ""
    }
    function nameLine(s) {
        if (s.origin) // a local source: its name and plan as magpie / CC Switch name them
            return planText(s.plan) ? s.name + " · " + planText(s.plan) : (s.name || "")
        if (s.id === "claude")
            return "Claude · 本地记录"
        const p = planText(s.plan)
        return p ? (s.name + " · " + p) : (s.name || "")
    }
    function statusText(s) { // daozai src/quota_ui.rs:703-711
        if (s.origin) { // where it came from, then why it may be old, else when it was read
            const head = [s.origin, s.account].filter(x => !!x).join(" · ")
            const t = s.updatedAt > 0 ? new Date(s.updatedAt) : null
            const when = !t ? "" : t.toDateString() === new Date(now).toDateString() ? two(t.getHours()) + ":" + two(t.getMinutes()) + " 更新"
                       : two(t.getMonth() + 1) + "/" + two(t.getDate()) + " " + two(t.getHours()) + ":" + two(t.getMinutes()) + " 更新"
            return [head, s.status || when].filter(x => !!x).join(" · ")
        }
        if (!(s.updatedAt > 0))
            return ""
        const t = new Date(s.updatedAt)
        const time = t.toDateString() === new Date(now).toDateString() ? two(t.getHours()) + ":" + two(t.getMinutes())
                   : two(t.getMonth() + 1) + "/" + two(t.getDate()) + " " + two(t.getHours()) + ":" + two(t.getMinutes())
        if (s.id === "claude")
            return "本地记录 · " + time
        return time + " 更新"
    }
    // DeepSeek "充值 ¥a · 赠送 ¥b" → [a, b]
    function walletPart(s, key) {
        const m = String(s.note || "").match(new RegExp(key + "\\s*([^·;]+)"))
        return m ? m[1].trim() : "—"
    }

    // text placed like egui: x anchor by h (0 left, 1 center, 2 right); y is the baseline, or the centre when mid
    component T: Text {
        property real ax: 0
        property real ay: 0
        property int h: 0
        property bool mid: false
        property real px: 11
        property int wt: Font.Normal
        x: h === 0 ? ax : h === 1 ? ax - implicitWidth / 2 : ax - implicitWidth
        y: mid ? ay - implicitHeight / 2 : ay - baselineOffset
        color: root.dzWHITE
        font.pixelSize: Math.round(px) // egui points → px (x.5 sizes round)
        font.weight: wt
        font.family: "Noto Sans SC"
        elide: Text.ElideRight
    }

    // one ring: remaining value 0..100 from the top, clockwise; dark track = mix(col, black, 0.8)
    component Ring: Shape {
        id: ring
        property real r
        property real w
        property real value
        property color col
        readonly property color dark: root.mix(col, "#000000", 0.8)
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath { // track
            strokeColor: ring.value >= 100 ? ring.col : ring.dark
            strokeWidth: ring.w; fillColor: "transparent"; capStyle: ShapePath.FlatCap
            PathAngleArc { centerX: root.dzRING_X; centerY: root.dzRING_Y; radiusX: ring.r; radiusY: ring.r; startAngle: -90; sweepAngle: 359.99 }
        }
        ShapePath { // what is left, round caps at both ends (quota_ui.rs:276)
            strokeColor: ring.value > 0 && ring.value < 100 ? ring.col : "transparent"
            strokeWidth: ring.w; fillColor: "transparent"; capStyle: ShapePath.RoundCap
            PathAngleArc { centerX: root.dzRING_X; centerY: root.dzRING_Y; radiusX: ring.r; radiusY: ring.r; startAngle: -90; sweepAngle: 360 * Math.min(100, Math.max(0, ring.value)) / 100 }
        }
    }

    // ---- empty: daozai src/quota_ui.rs:666-672 --------------------------------------------------------------
    Item {
        anchors.fill: parent
        visible: root.services.length === 0
        T { ax: 43; ay: 61; px: 13; wt: Font.Bold; text: "还没有添加 AI 账号" }
        T { ax: 43; ay: 80; px: 10.5; color: root.dzGRAY; text: "连接 AI 账号，查看剩余额度" }
        Rectangle {
            x: 43; y: 92; width: 94; height: 24; radius: 12
            color: addMa.containsMouse ? root.dzBTN_HOVER : root.dzBTN
            MouseArea { id: addMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor }
        }
        T { ax: 90; ay: 108; h: 1; px: 10; wt: Font.DemiBold; text: "添加账号" }
    }

    // ---- chips: daozai src/quota_ui.rs:677-697 -------------------------------------------------------------
    Repeater {
        model: root.services.length > 3 ? [[42, -1, "‹"], [357, 1, "›"]] : []
        Item {
            required property var modelData
            x: modelData[0] - 7; y: 30; width: 18; height: 19
            T { ax: 9; ay: 14; h: 1; px: 13; color: root.dzGRAY; text: parent.modelData[2] }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    const n = root.services.length
                    root.picked = root.services[((root.pos + parent.modelData[1]) % n + n) % n].id
                }
            }
        }
    }
    Repeater {
        model: root.services.slice(root.start, root.start + 3)
        Rectangle {
            id: chip
            objectName: "quotaChip"
            required property var modelData
            required property int index
            readonly property bool on: root.start + index === root.pos
            readonly property var cols: root.colorsOf(modelData)
            x: root.dzCHIP_X0 + index * root.dzCHIP_STEP; y: root.dzCHIP_Y
            width: root.dzCHIP_W; height: root.dzCHIP_H; radius: height / 2
            color: on ? root.fifth(cols[0]) : chipMa.containsMouse ? root.dzBTN_HOVER : "#000000"
            T {
                ax: 47; ay: 15; h: 1; px: 10.5
                width: Math.min(implicitWidth, 84)
                x: 47 - width / 2
                text: chip.modelData.name || ""
                color: chip.on ? chip.cols[1] : root.dzGRAY
            }
            MouseArea { id: chipMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.picked = chip.modelData.id }
        }
    }

    // ---- ring accounts (Claude Code, Codex): daozai src/quota_ui.rs:880-894 ---------------------------------
    Item {
        id: ringView
        anchors.fill: parent
        readonly property bool balance: !!root.shown.balance || root.shown.id === "deepseek"
        visible: root.services.length > 0 && !balance
        readonly property var ws: root.rings(root.shown)
        readonly property bool dual: ws.length > 1
        readonly property var cols: root.colorsOf(root.shown)
        // quota_ui.rs:262-264: dual stroke 6.5, gap 3; single stroke size·0.102
        readonly property real stroke: dual ? 6.5 : Math.min(6.5, Math.max(3, root.dzRING_SIZE * 0.102))
        readonly property real radius: root.dzRING_SIZE / 2 - stroke / 2 - 1

        Repeater {
            model: ringView.ws
            Ring {
                required property var modelData
                required property int index
                r: ringView.radius - index * (ringView.stroke + 3)
                w: ringView.stroke
                value: root.remainPct(modelData)
                col: ringView.cols[index]
            }
        }
        Image { // a local source's logo in the middle, 24
            visible: ringView.dual && source != ""
            x: root.dzRING_X - 12; y: root.dzRING_Y - 12; width: 24; height: 24
            sourceSize: Qt.size(48, 48); smooth: true; mipmap: true; fillMode: Image.PreserveAspectFit
            source: root.logoOf(root.shown)
        }
        BrandIcon { // dual: the mark in the middle, 24 (quota_ui.rs:291)
            visible: ringView.dual && root.logoOf(root.shown) === ""
            x: root.dzRING_X - 12; y: root.dzRING_Y - 12
            size: 24; brand: root.brandOf(root.shown); name: root.shown.name || ""; color: root.dzWHITE
        }
        Item { // single: the number, 28 Bold (22 past two digits) + "%" 11 Semibold dzGRAY (quota_ui.rs:281)
            visible: !ringView.dual
            readonly property string v: ringView.ws.length ? String(Math.round(root.remainPct(ringView.ws[0]))) : ""
            T {
                id: num; visible: parent.v !== ""
                px: parent.v.length > 2 ? 22 : 28; wt: Font.Bold; mid: true; ay: root.dzRING_Y
                ax: root.dzRING_X - (implicitWidth + pct.implicitWidth + 2) / 2
                text: parent.v
            }
            T { id: pct; visible: num.visible; px: 11; wt: Font.DemiBold; color: root.dzGRAY; mid: true; ay: root.dzRING_Y + 3; ax: num.x + num.implicitWidth + 2; text: "%" }
            T { visible: parent.v === "" && ringView.ws.length === 0; ax: root.dzRING_X; ay: root.dzRING_Y; h: 1; mid: true; px: 24; wt: Font.DemiBold; color: root.dzDIM; text: "—" }
        }

        T { objectName: "quotaName"; ax: 157; ay: 64; px: 12; wt: Font.DemiBold; width: Math.min(implicitWidth, 145); text: root.nameLine(root.shown) }

        // two windows: 剩余 + rows at y 86 / 121 (quota_ui.rs:889-894)
        T { visible: ringView.dual; ax: 355; ay: 64; h: 2; px: 10.5; color: root.dzGRAY; text: "剩余" }
        Repeater {
            model: ringView.dual ? ringView.ws : []
            Item {
                objectName: "quotaWindow"
                required property var modelData
                required property int index
                readonly property real yy: 86 + index * 35
                Rectangle { x: 159 - 2.5; y: parent.yy - 4 - 2.5; width: 5; height: 5; radius: 2.5; color: ringView.cols[parent.index] }
                T { ax: 168; ay: parent.yy; px: 11.5; wt: Font.DemiBold; text: root.label(parent.modelData) }
                T { ax: 168; ay: parent.yy + 17; px: 11; color: root.dzGRAY; width: Math.min(implicitWidth, 185); text: root.resetText(parent.modelData) }
                T { ax: 355; ay: parent.yy + 4; h: 2; mid: true; px: 22; wt: Font.DemiBold; text: root.valueText(parent.modelData) }
            }
        }
        // one window: "<name>剩余" + reset (quota_ui.rs:885-888)
        T { visible: ringView.ws.length === 1; ax: 157; ay: 103; px: 12; wt: Font.DemiBold; text: ringView.ws.length ? root.label(ringView.ws[0]) + "剩余" : "" }
        T { visible: ringView.ws.length === 1; ax: 157; ay: 124; px: 11; color: root.dzGRAY; width: Math.min(implicitWidth, 197); text: ringView.ws.length ? root.resetText(ringView.ws[0]) : "" }
        // no numbers: why, 11 dzGRAY wrapped 2 lines at 157,103 (quota_ui.rs:895)
        Text {
            visible: ringView.ws.length === 0
            x: 157; y: 103 - fontMetrics.ascent; width: 197
            text: root.shown.note || "等待更新额度"
            color: root.dzGRAY; font.pixelSize: 11; font.family: "Noto Sans SC"
            wrapMode: Text.WrapAnywhere; maximumLineCount: 2; elide: Text.ElideRight
            lineHeight: 17; lineHeightMode: Text.FixedHeight
            FontMetrics { id: fontMetrics; font.pixelSize: 11; font.family: "Noto Sans SC" }
        }
    }

    // ---- DeepSeek balance: daozai src/quota_ui.rs:731-748 ---------------------------------------------------
    Item {
        anchors.fill: parent
        visible: root.services.length > 0 && ringView.balance
        Image { // a local source (magpie account, relay): its logo where DeepSeek's badge sits
            visible: root.shown.id !== "deepseek"
            x: 85 - 20; y: 105 - 20; width: 40; height: 40
            sourceSize: Qt.size(80, 80); smooth: true; mipmap: true; fillMode: Image.PreserveAspectFit
            source: root.logoOf(root.shown)
        }
        Rectangle { // deepseek_badge: circle r48/100 fill #e9edff rim #cfd7ff 3/100, whale 75 % (quota_ui.rs:241)
            visible: root.shown.id === "deepseek"
            x: 85 - 24; y: 105 - 24; width: 48; height: 48; radius: 24
            color: "#e9edff"; border.color: "#cfd7ff"; border.width: 1.5
            BrandIcon { anchors.centerIn: parent; size: 37; brand: "deepseek"; name: "DeepSeek"; color: root.dzDEEPSEEK_BLUE }
        }
        readonly property bool hasWallet: !!root.shown.balance
        readonly property bool available: !root.shown.alert
        T { visible: parent.hasWallet; ax: 125; ay: 81; px: 10.5; color: root.dzGRAY; text: parent.available ? "可用余额" : "余额不可用" }
        T {
            objectName: "quotaBalance"
            visible: parent.hasWallet; ax: 125; ay: 109; wt: Font.DemiBold
            px: 23; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 10; width: Math.min(implicitWidth, 145)
            color: parent.available ? root.dzWHITE : root.dzWARN
            text: root.shown.balance || ""
        }
        Repeater {
            model: parent.hasWallet && root.shown.id === "deepseek" ? [[90, "充值"], [118, "赠送"]] : []
            Item {
                required property var modelData
                T { ax: 281; ay: parent.modelData[0]; px: 10; color: root.dzGRAY; text: parent.modelData[1] }
                T { ax: 357; ay: parent.modelData[0]; h: 2; px: 10; wt: Font.DemiBold; text: root.walletPart(root.shown, parent.modelData[1]) }
            }
        }
        Text { // no balance yet: why (quota_ui.rs:749)
            visible: !parent.hasWallet
            x: 125; y: 92 - 11; width: 226
            text: root.shown.note || "等待更新余额"
            color: root.dzGRAY; font.pixelSize: 11; font.family: "Noto Sans SC"
            wrapMode: Text.WrapAnywhere; maximumLineCount: 3; elide: Text.ElideRight
            lineHeight: 17; lineHeightMode: Text.FixedHeight
        }
    }

    // ---- status line y 154: daozai src/quota_ui.rs:712-713 --------------------------------------------------
    T {
        visible: root.services.length > 0 && text !== ""
        ax: ringView.balance ? 125 : 157; ay: 154; mid: true; px: 10; color: root.dzDIM
        width: Math.min(implicitWidth, 357 - ax)
        text: root.statusText(root.shown)
    }
}
