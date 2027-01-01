// island.js: how a card maps onto the island (which page and compact elements it uses), shared by the views.
.pragma library

// media | voice | proxy | approval | reminder | progress | agenda | weather | notify | otp | shelf | clip | quota | osd | stat
function template(c) {
    if (!c)
        return ""
    if (c.kind === "quota")
        return "quota" // AI usage windows (aiquota provider): QuotaPage, on the pill only while urgency >= 1
    if (c.kind === "osd")
        return "osd" // a system notice (volume, a lock key, power): shown over the pill for a moment, never a page
    if (c.provider === "voice" || c.kind === "voice")
        return "voice"
    if (c.kind === "toggle")
        return "proxy"
    if (c.kind === "video")
        return "media" // the same page and pill as a song, with a film glyph and no light (video())
    return ["media", "approval", "reminder", "progress", "agenda", "weather", "notify", "otp", "shelf", "clip"].indexOf(c.kind) >= 0 ? c.kind : "stat"
}

// a media card that plays a video rather than a song (mpris: media_kind.cpp)
function video(c) {
    return !!c && c.kind === "video"
}

// approval cards at urgency 3 are high risk: red tint, every screen (docs/contract.md)
function highRisk(c) {
    return !!c && c.kind === "approval" && c.urgency >= 3
}

// "↑1.2 MB/s  ↓8.6 MB/s" -> { up: "1.2 MB/s", down: "8.6 MB/s" }, null when the value is not a speed pair
function speeds(v) {
    const m = /↑\s*([^↓]+?)\s*↓\s*(.+)$/.exec(v || "")
    return m ? { up: m[1].trim(), down: m[2].trim() } : null
}

// the island's own mark: the mascot face (assets/face-128.png), drawn by CardIcon for this name
const face = "hx:face"
// a microphone (Lucide "mic", MicGlyph.qml): the voice activity's one glyph
const mic = "hx:mic"

function picture(icon) {
    return /^(file|qrc|https?):/.test(icon || "")
}

// each provider's own glyph: the fallback when a card's icon cannot be drawn (an app icon missing from the theme,
// a name outside HX-UI-Qt's bundled Lucide set). tests/tst_icons.cpp checks every entry is drawable
const providerGlyph = {
    "agenda": "calendar",
    "aiquota": "gauge",
    "hako": "hard-drive",
    "mpris": "music",
    "net": "arrow-up-down",
    "notify": "bell",
    "pxy": "globe",
    "webx": "server",
    "hx-tokei": "clock",
    "top": "activity",
    "sys": "activity",
    "reminder": "bell",
    "archguard": "shield",
    "push": "bell",
    "voice": "hx:mic",
    "weather": "cloud",
    "shelf": "package",
    "clip": "clipboard",
    "osd": "sliders-horizontal"
}

function fallback(c) {
    if (!c)
        return ""
    if (template(c) === "reminder")
        return "bell"
    const p = (c.provider || c.id || "").replace(/^dbus:/, "").split(/[\/.]/)[0]
    return providerGlyph[p] || ""
}

// the glyph a card shows when its icon is not a picture: "icon|fallback" (CardIcon draws the first that it can)
function glyph(c) {
    if (!c)
        return face
    const t = template(c)
    if (t === "voice")
        return mic
    if (t === "approval")
        return "shield"
    if (t === "media" && !picture(c.icon))
        return video(c) ? "film" : face
    if (picture(c.icon))
        return c.icon
    const f = fallback(c)
    return (c.icon || "") + (f ? "|" + f : "") || face
}

// the compact pill's leading spot: the album art when there is one, else the island's face
function lead(c) {
    if (c && template(c) === "voice")
        return mic // voice is the mic + its level, nothing else (no words travel with it)
    if (c && (template(c) === "notify" || template(c) === "otp") && c.icon)
        return c.icon + "|" + face // the app the notification is from
    return c && template(c) === "media" && picture(c.icon) ? c.icon : face
}

// the compact pill's middle: a glyph and a few words saying what is going on
function liveGlyph(c) {
    switch (template(c)) {
    case "media": return video(c) ? "film" : "music"
    case "approval": return c.urgency >= 2 ? "shield" : "shield-check"
    case "reminder": return c.icon && !picture(c.icon) ? c.icon : "bell" // webx: bell; weather: umbrella
    case "voice": return ""
    case "progress": return c.icon === "timer" ? "timer" : "loader-circle" // the focus run is a timer
    case "otp": return "key"
    case "notify": return "inbox"
    case "shelf": return "package"
    default: return c && c.icon && !picture(c.icon) ? c.icon : "activity"
    }
}

function liveLabel(c) {
    if (!c)
        return ""
    switch (template(c)) {
    case "media": return c.title || (video(c) ? "正在播放视频" : "正在播放")
    case "approval": return c.urgency >= 2 ? "需要授权" : c.title || "已处理"
    case "reminder": return c.title || "提醒"
    case "voice": return ""
    case "progress": return c.title || "进行中"
    case "otp": return "验证码 " + maskOtp(c.value)
    case "notify": return c.title || "通知" // the count is the trailing part
    case "shelf": return c.title || "置物架"
    case "osd": return c.title || ""
    default: return c.value || c.title || ""
    }
}

// "482910" -> "4****0": a verification code wherever it is only previewed (= notify_parse maskOtp)
function maskOtp(code) {
    const s = String(code || "")
    return s.length <= 2 ? "*".repeat(s.length) : s[0] + "*".repeat(s.length - 2) + s[s.length - 1]
}

// the system notice to show in the pill right now (the osd provider keeps one card, gone after a moment), or null
function notice(cards) {
    for (let i = 0; i < cards.length; ++i)
        if (template(cards[i]) === "osd")
            return cards[i]
    return null
}

// the pill's default priority (= islandcore Config::defaultCompact(), config.json "compact")
const compactDefault = ["approval", "otp", "voice", "reminder", "media", "progress", "quota", "notify"]

// Where a card ranks in the collapsed pill: its index in `kinds` while it is a live, time-sensitive activity, else -1.
// approval waiting (urgency >= 2), recording, reminder firing, song playing, job running. Kinds a user adds to
// config "compact" beyond these (proxy, stat) count while urgency >= 1
// "org.kde.elisa.desktop" -> ["org.kde.elisa", "elisa"]: a desktop entry, a window class or an MPRIS name, compared
// case-blind, the reverse-DNS form also by its last part
function appNames(s) {
    const n = String(s || "").trim().toLowerCase().replace(/\.desktop$/, "")
    if (n === "")
        return []
    const last = n.split(".").pop()
    return last !== n ? [n, last] : [n]
}

// the card's app is in front: its process, or its app by name, is the focused window or the fullscreen / maximised
// one on the focused screen (hub.frontApps, from the KWin script). The user is looking at it, so the island does
// not pop up for it. What asks for the user (approval, reminder, the voice input, urgency 3) always shows
function inFront(c, front) {
    if (!c || !front || !front.length || c.urgency >= 3)
        return false
    const t = template(c)
    if (t === "approval" || t === "reminder" || t === "voice" || t === "otp")
        return false
    const mine = appNames(c.app)
    for (let i = 0; i < front.length; ++i) {
        const w = front[i]
        if (c.pid > 0 && w.pid === c.pid)
            return true
        const theirs = appNames(w.app).concat(appNames(w.cls))
        if (mine.some(n => theirs.indexOf(n) >= 0))
            return true
    }
    return false
}

function liveRank(c, kinds, front) {
    if (!c || inFront(c, front))
        return -1
    const t = template(c)
    if (t === "osd")
        return -1 // IslandSurface lays it over the pill (notice()); it never takes the pill or a page from the user
    const i = (kinds && kinds.length !== undefined ? kinds : compactDefault).indexOf(t)
    if (i < 0)
        return -1
    switch (t) {
    case "approval": return c.urgency >= 1 ? i : -1 // 1: a few seconds' notice that something was approved for you
    case "voice": return c.active || c.urgency >= 2 ? i : -1
    case "reminder": return c.urgency >= 3 || c.active ? i : -1
    case "media": return c.active ? i : -1
    case "progress": return c.active ? i : -1
    case "otp": return i // shown until it is copied away or hides itself
    case "shelf": return c.active ? i : -1 // only when config "compact" lists it
    default: return c.urgency >= 1 ? i : -1
    }
}

// the live activities in pill order: by rank, then in the hub's order
function liveCards(cards, kinds, front) {
    const ranked = []
    for (let i = 0; i < cards.length; ++i) {
        const r = liveRank(cards[i], kinds, front)
        if (r >= 0)
            ranked.push({ r: r, i: i, c: cards[i] })
    }
    ranked.sort((a, b) => a.r - b.r || a.i - b.i)
    return ranked.map(x => x.c)
}

function mmss(ms) {
    if (!(ms >= 0))
        return "--:--"
    const s = Math.floor(ms / 1000)
    return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
}

function action(c, part) {
    const list = c && c.actions ? c.actions : []
    for (let i = 0; i < list.length; ++i)
        if (list[i].id.indexOf(part) >= 0)
            return list[i]
    return null
}

// ---- the expanded island's pages (HX-Island#80 spec §2, §3) ----
// At most 8 pages, flipped with the ‹ › arrows, the wheel or the page dots; which ones and in what order is config
// `pages` (Hub.pages). Each card belongs to one page (pageOf); a page with no card shows its empty state. A page
// whose component shows all its cards at once (`merged`; with `own`, only those providers' cards, the rest a stop
// each) is one stop in the ring; until a page merges its cards, each of its cards is a stop of its own and they
// share the page's dot. Page components may override titleParts and
// accent with their own properties. The island is black in both themes, so these colours are fixed like
// IslandShape's fill (岛仔 classic black, daozai src/theme.rs)
const pageDefs = {
    "music":     { titleParts: ["音乐", "播放"], accent: "#ff6f9c", merged: false, empty: "没有正在播放的音乐" },
    "workbench": { titleParts: ["工作", "台"],   accent: "#30d158", merged: true,  empty: "今天没有日程和待办", file: "WorkbenchPage.qml" },
    "focus":     { titleParts: ["番茄", "专注"], accent: "#fd685c", merged: true,  empty: "没有进行中的专注", file: "FocusPage.qml" },
    "weather":   { titleParts: ["天气", "预报"], accent: "#3eacf8", merged: false, empty: "还没有天气数据" },
    "quota":     { titleParts: ["AI ", "额度"],  accent: "#a970ff", merged: true,  empty: "还没有 AI 额度数据" },
    "stat":      { titleParts: ["系统", "性能"], accent: "#66dbff", merged: true,  empty: "没有系统状态", file: "SysPage.qml",
                   own: ["top", "net", "pxy"] },
    "tray":      { titleParts: ["系统", "托盘"], accent: "#ffc43d", merged: true,  empty: "托盘里没有图标" }
}
const pageKeysDefault = ["music", "workbench", "focus", "weather", "quota", "stat", "tray"]
const maxPages = 8

// the island's fixed palette and type scale (spec §4), for the frame and the pages
const style = {
    card: "#1c1c1e",      // a page's right-hand list card, radius 14
    cardRadius: 14,
    button: "#2c2c2e",    // a capsule button
    arrow: "#2a2a2a",     // the ‹ › discs
    dot: "#5a5a5a",       // a page dot
    dim: "#8e8e93",       // secondary text
    date: "#d2d2d6",      // the top bar's date
    hero: 44, title: 16, body: 14, meta: 12
}

// config pages -> the keys this build knows, in order, at most maxPages (unknown keys dropped)
function pageKeys(list) {
    const out = []
    const src = list && list.length !== undefined && list.length > 0 ? list : pageKeysDefault
    for (let i = 0; i < src.length && out.length < maxPages; ++i)
        if (pageDefs[src[i]] && out.indexOf(src[i]) < 0)
            out.push(src[i])
    return out.length ? out : pageKeysDefault.slice()
}

// an activity that pops over the island while it lasts and never takes a page or a dot: a system notice, an
// approval, the voice input, a verification code, a reminder firing
function isTransient(c) {
    if (!c)
        return false
    const t = template(c)
    if (t === "osd" || t === "approval" || t === "voice" || t === "otp")
        return true
    return t === "reminder" && c.provider !== "weather" && (c.urgency >= 3 || !!c.active)
}

// the page a card is on ("" for a transient one)
function pageOf(c) {
    if (!c || isTransient(c))
        return ""
    switch (template(c)) {
    case "media": return "music"
    case "agenda": case "notify": case "shelf": case "clip": return "workbench"
    case "reminder": return c.provider === "weather" ? "weather" : "workbench"
    case "weather": return "weather"
    case "quota": return "quota"
    case "progress": return c.provider === "agenda" ? "focus" : "stat"
    default: return "stat" // stats, toggles (proxy), jobs
    }
}
function pageOfId(id, c) {
    return id === "tray" ? "tray" : id.indexOf("page:") === 0 ? id.slice(5) : pageOf(c)
}

// the stops of the ring: [{ key, id }] in page order; id is a card id, "tray", or "page:<key>" for a page with no
// card. ids: the page ids in their (locked) order (PageFocus.order); current: the id shown, kept as the stop of a
// merged page; known: id -> page key as last seen, so a card that is away for a moment while the island is open
// (re-sorting, or gone with its page shown as a stand-in) keeps its stop
function pageRing(keys, ids, cardById, current, known) {
    const out = []
    const keyOf = id => cardById[id] ? pageOfId(id, cardById[id]) : known && known[id] !== undefined ? known[id] : pageOfId(id, null)
    for (let k = 0; k < keys.length; ++k) {
        const key = keys[k]
        const mine = []
        for (let i = 0; i < ids.length; ++i)
            if (keyOf(ids[i]) === key)
                mine.push(ids[i])
        if (!mine.length)
            out.push({ key: key, id: "page:" + key })
        else if (pageDefs[key].merged) {
            // `own`: only these providers' cards merge into the page's one stop; any other card is a stop of its own
            const own = pageDefs[key].own
            const group = own ? mine.filter(id => own.indexOf((cardById[id] || {}).provider) >= 0) : mine
            if (group.length)
                out.push({ key: key, id: group.indexOf(current) >= 0 ? current : group[0] })
            for (let i = 0; i < mine.length; ++i)
                if (group.indexOf(mine[i]) < 0)
                    out.push({ key: key, id: mine[i] })
        }
        else
            for (let i = 0; i < mine.length; ++i)
                out.push({ key: key, id: mine[i] })
    }
    return out
}

// the cards on a page, in the ring's order
function pageCards(key, ids, cardById) {
    const out = []
    for (let i = 0; i < ids.length; ++i) {
        const c = cardById[ids[i]]
        if (c && pageOfId(ids[i], c) === key)
            out.push(c)
    }
    return out
}

// the two-colour title of a transient activity
function transientTitle(c) {
    switch (template(c)) {
    case "approval": return { titleParts: ["需要", "授权"], accent: c && c.urgency >= 3 ? "#ff5a5a" : "#ffc43d" }
    case "voice": return { titleParts: ["正在", "听写"], accent: "#ff5a5a" }
    case "otp": return { titleParts: ["验证", "码"], accent: "#30d158" }
    case "reminder": return { titleParts: ["到点", "提醒"], accent: "#3eacf8" }
    default: return { titleParts: ["提", "醒"], accent: "#ffc43d" }
    }
}
