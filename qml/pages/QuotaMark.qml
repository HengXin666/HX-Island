// QuotaMark: one AI service as 岛仔 draws it: its mark in white inside a ring of its colour, the ring showing what is
// left on a track of the same colour, dimmed. With `dual` (the quota page's dial) the first window (5 小时) is the outer
// ring and the second (每周) the inner one; otherwise one ring shows the window nearest its limit (the compact pill).
// A window at or past the service's alertPct turns the warning colour; a service with no windows (a balance) shows the
// full track. `ink` is the service's colour, for the rest of the page.
//   QuotaMark { service: item; size: 26 }                     // compact pill
//   QuotaMark { service: shown; size: 78; dual: true }        // quota page
import QtQuick
import HxUi

Item {
    id: root
    property var service: ({})
    property int size: 26
    property bool dual: false
    readonly property var windows: (service.windows || []).slice(0, 2)
    readonly property real hot: (service.alertPct || 80) / 100
    // 岛仔's colour per service (Codex violet, Claude orange, Kimi blue, Gemini cyan ...), by id then by name
    readonly property string key: String(service.id || "") + " " + String(service.name || "").toLowerCase()
    readonly property color ink: {
        const k = key
        const has = w => k.indexOf(w) >= 0
        return has("codex") || has("opencode") || has("kiro") ? "#8e43ff"
             : has("claude") ? "#ff741a"
             : has("gemini") ? "#00d5f2"
             : has("deepseek") ? "#4d6bfe"
             : has("workbuddy") || has("grok") ? "#34dd91"
             : has("minimax") ? "#ff2b84"
             : has("kimi") || has("glm") || has("zcode") || has("doubao") ? "#287eff"
             : "#00d5f2"
    }
    readonly property string brand: {
        const k = key
        const has = w => k.indexOf(w) >= 0
        return has("codex") ? "openai" : has("claude") ? "claude" : has("gemini") ? "googlegemini"
             : has("deepseek") ? "deepseek" : has("kimi") ? "moonshot" : has("glm") ? "zhipu"
             : has("minimax") ? "minimax" : has("doubao") ? "doubao" : has("grok") ? "grok" : ""
    }
    function remain(w) { return !w ? -1 : w.reset ? 1 : w.used >= 0 ? Math.max(0, 1 - w.used) : -1 }
    function warm(w) { return !!w && !w.reset && w.used >= hot }
    // the window nearest its limit
    readonly property var tight: {
        let t = null
        for (const w of windows)
            if (remain(w) >= 0 && (!t || remain(w) < remain(t)))
                t = w
        return t
    }
    readonly property real thickness: Math.max(3, Math.round(size * (dual ? 0.09 : 0.1)))
    readonly property color track: Qt.rgba(ink.r, ink.g, ink.b, 0.28)
    implicitWidth: size
    implicitHeight: size

    ProgressRing { // outer: the first window, or the tightest one alone
        objectName: "quotaRing"
        anchors.centerIn: parent
        size: root.size; thickness: root.thickness
        readonly property var w: root.dual ? root.windows[0] : root.tight
        value: w ? Math.max(0, root.remain(w)) : root.windows.length ? 0 : 1
        color: root.warm(w) ? Theme.warning : root.ink
        trackColor: w && root.remain(w) === 0 ? Theme.warningSoft : root.track
    }
    ProgressRing { // inner: the second window
        visible: root.dual && root.windows.length > 1
        anchors.centerIn: parent
        size: root.size - 2 * root.thickness - Math.round(root.size * 0.07) * 2
        thickness: Math.max(3, root.thickness - 1)
        readonly property var w: root.windows.length > 1 ? root.windows[1] : null
        value: w ? Math.max(0, root.remain(w)) : 0
        color: root.warm(w) ? Theme.warning : root.ink
        trackColor: w && root.remain(w) === 0 ? Theme.warningSoft : root.track
    }
    BrandIcon {
        anchors.centerIn: parent
        brand: root.brand
        name: root.service.name || ""
        size: Math.round(root.size * (root.dual ? 0.36 : 0.5))
        color: "#ffffff"
    }
}
