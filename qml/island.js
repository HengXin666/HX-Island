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
    "tokei": "clock",
    "hxidm": "download",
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
        return video(c) ? "film" : "music"
    if (picture(c.icon))
        return c.icon
    const f = fallback(c)
    return (c.icon || "") + (f ? "|" + f : "") || face
}

// the compact pill's leading spot: the album art, or the app a notification / code is from; nothing otherwise.
// (it used to fall back to the island's mascot face, which says nothing about the activity: the label's glyph
// after it already does, #54 u1 audit)
function lead(c) {
    if (c && template(c) === "voice")
        return mic // voice is the mic + its level, nothing else (no words travel with it)
    if (c && (template(c) === "notify" || template(c) === "otp") && c.icon)
        return c.icon
    return c && template(c) === "media" && picture(c.icon) ? c.icon : ""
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

// 岛仔 page registry (daozai src/app.rs:102) in its default order (daozai src/model.rs:575 page_order
// [12,0,1,2,3,4,5,6,7,8,11,9,10], visible_pages: 系统性能/工作台 off). Each entry: the QML page file a lane owns
// (loaded by name, guarded) and the card templates / providers that feed it.
const daozaiPages = [
    { key: "music", icon: "dz:music",       name: "音乐",     file: "MediaPage.qml",      kinds: ["media"] },
    { key: "focus", icon: "dz:focus",       name: "专注",     file: "FocusPage.qml",      kinds: ["progress", "focus"] },
    { key: "health", icon: "dz:health",      name: "健康",     file: "HealthPage.qml",     kinds: ["reminder", "health"] },
    { key: "shelf", icon: "dz:shelf",       name: "置物架",   file: "ShelfPage.qml",      kinds: ["shelf", "clip"] },
    { key: "tasks", icon: "dz:tasks",       name: "待办",     file: "TodoPage.qml",       kinds: ["todo"] },
    { key: "mail", icon: "dz:mail",        name: "邮箱",     file: "MailPage.qml",       kinds: ["notify", "otp", "mail"] },
    { key: "quota", icon: "dz:quota",       name: "AI 额度",  file: "QuotaPage.qml",      kinds: ["quota"] },
    { key: "calendar", icon: "dz:calendar",    name: "日程",     file: "AgendaPage.qml",     kinds: ["agenda"] },
    { key: "weather", icon: "dz:weather",     name: "天气",     file: "WeatherPage.qml",    kinds: ["weather"] },
    { key: "time-island", icon: "dz:time-island", name: "时光岛",   file: "TimeIslandPage.qml", kinds: ["timeisland"] },
    { key: "performance", icon: "dz:performance", name: "系统性能", file: "StatPage.qml",       kinds: ["stat"], off: true },
    { key: "wireless", icon: "dz:wireless",    name: "无线设备", file: "WirelessPage.qml",   kinds: ["wireless", "bluetooth"] },
    // 岛仔's 工作台 slot (daozai src/app.rs:102 OFFICE_PAGE 12, first in page_order): the owner's HX apps (HxAppsPage)
    { key: "hx-apps", icon: "dz:hx-apps",     name: "HX 应用",  file: "HxAppsPage.qml",     kinds: [] },
]
const hxAppsSlot = 12
// the owner's HX apps, in the order the HX 应用 page lists them: the card providers each one feeds (docs/providers.md;
// D-Bus apps are "dbus:<name>" after org.hx.Island1.Provider.) and the app's own icon in his icon theme
// (HX-Home wiki/shared/app-icons.md)
const hxApps = [
    { key: "pxy",   name: "HX-Pxy",   icon: "hx-pxy",               glyph: "globe",     providers: ["pxy"] },
    { key: "idm",   name: "HX-IDM",   icon: "hx-idm",               glyph: "download",  providers: ["dbus:hxidm", "dbus:hx-idm"] },
    { key: "tokei", name: "HX-Tokei", icon: "hx-tokei",             glyph: "clock",     providers: ["dbus:tokei", "dbus:hx-tokei", "dbus:hxtokei"] },
    { key: "hako",  name: "HX-Hako",  icon: "hx-hako",              glyph: "hard-drive", providers: ["hako"] },
    { key: "webx",  name: "HX-webx",  icon: "hx-webx",              glyph: "server",    providers: ["webx"] },
    { key: "top",   name: "HX-Top",   icon: "com.hengxin666.HXTop", glyph: "activity",  providers: ["top"] },
]
// the HX app a card comes from (an hxApps entry), null for everything else. webx's reminders are the 健康 page's
// (they also fire from a local file when webx is down), not a sign webx runs
function hxAppOf(c) {
    if (!c || template(c) === "osd" || (c.provider === "webx" && template(c) === "reminder"))
        return null
    for (const a of hxApps)
        if (a.providers.indexOf(c.provider) >= 0)
            return a
    return null
}
// the cards of the HX apps that run, grouped per app in hxApps order: [{ app, cards: [...] }]
function hxAppRows(cards) {
    const out = []
    for (const a of hxApps) {
        const mine = (cards || []).filter(c => hxAppOf(c) === a)
        if (mine.length)
            out.push({ app: a, cards: mine })
    }
    return out
}
// the 岛仔 page a card belongs to (its index in daozaiPages), 99 for pages 岛仔 has none for (tray, banners)
function daozaiIndex(c) {
    if (!c)
        return 99
    const t = template(c)
    if (t === "osd" || c.kind === "banner" || c.kind === "battery") // a notification banner belongs to no page, nor does
        return 99                                                    // the battery (resident bar only; page_registry.cpp pageOfCard)
    // an HX app's cards feed the HX 应用 page (HX-IDM's progress card is a download, not a 专注 timer); HX-Top keeps
    // its 系统性能 overview and shows on HX 应用 as well (page_registry.cpp pageOfCard / contributions)
    const app = hxAppOf(c)
    if (app && app.key !== "top")
        return hxAppsSlot
    // the card's own kind first (wireless / bluetooth, todo: their template is "stat"), as page_registry.cpp pageOfCard
    for (let i = 0; i < daozaiPages.length; ++i)
        if (daozaiPages[i].kinds.indexOf(c.kind) >= 0)
            return i
    for (let i = 0; i < daozaiPages.length; ++i)
        if (daozaiPages[i].kinds.indexOf(t) >= 0 || daozaiPages[i].kinds.indexOf(c.provider) >= 0)
            return i
    return 99
}
// the 岛仔 page slot a pager entry belongs to: a card's daozaiIndex, a card-less page "dz:<key>", the tray 98
function slotOf(id, c) {
    if (id === "tray")
        return 98
    if (id.indexOf("dz:") === 0) {
        for (let i = 0; i < daozaiPages.length; ++i)
            if ("dz:" + daozaiPages[i].key === id)
                return i
        return 99
    }
    return daozaiIndex(c)
}
// 岛仔 pages that are on: config.json pages.enabled ({key: bool}, settings 页面管理) over 岛仔's defaults
// (visible_pages, daozai src/model.rs:575)
function pageOn(i, enabled) {
    if (i < 0 || i >= daozaiPages.length)
        return false
    const set = enabled ? enabled[daozaiPages[i].key] : undefined
    return set === undefined ? !daozaiPages[i].off : !!set
}
// 岛仔's default page order: 工作台's slot (HX 应用) first, then the rest (daozai src/model.rs:575 page_order [12,0,...])
function defaultPageOrder() {
    return [daozaiPages[hxAppsSlot]].concat(daozaiPages.filter((p, i) => i !== hxAppsSlot))
}
// where page slot i sits in the island's page order: config.json pages.order (page keys, settings 页面管理) first,
// the pages it leaves out (or an empty / unset order) after them in 岛仔's default order. Slots past the pages (the
// tray 98, cards with no page 99) keep their number, so they stay last
function pagePos(i, order) {
    if (i < 0 || i >= daozaiPages.length)
        return i
    const seen = {}, keys = []
    for (const k of (order || []))
        if (typeof k === "string" && !seen[k] && daozaiPages.some(p => p.key === k)) { seen[k] = true; keys.push(k) }
    for (const p of defaultPageOrder())
        if (!seen[p.key]) keys.push(p.key)
    return keys.indexOf(daozaiPages[i].key)
}
// a 岛仔 page slot the island shows: visible (PageRegistry.visiblePages: on AND has content, page_registry.h) when
// the registry is there, else on (pageOn; screenshots and tests without a registry)
function slotShown(i, enabled, visible) {
    if (i < 0 || i >= daozaiPages.length)
        return false
    return visible ? visible.indexOf(daozaiPages[i].key) >= 0 : pageOn(i, enabled)
}
// the pager input: every card ({id, rank, slot}) whose page is shown, plus one card-less entry per shown 岛仔 page
// with no card. A page with nothing to show is not in it at all (visible: PageRegistry.visiblePages, null without a
// registry). slot is the page's place in the page order (pagePos), which PageFocus sorts by
function pagerEntries(cards, kinds, front, enabled, order, visible) {
    const out = [], have = {}
    for (const c of cards) {
        if (template(c) === "osd")
            continue
        const s = daozaiIndex(c)
        if (visible && s < daozaiPages.length && !slotShown(s, enabled, visible))
            continue
        have[s] = true
        out.push({ id: c.id, rank: liveRank(c, kinds, front), slot: pagePos(s, order) })
    }
    for (let i = 0; i < daozaiPages.length; ++i)
        // without a registry, HX 应用 (no kinds of its own, only the HX apps' cards) has no empty state to lead with
        if (slotShown(i, enabled, visible || null) && !have[i] && (visible || i !== hxAppsSlot))
            out.push({ id: "dz:" + daozaiPages[i].key, rank: -1, slot: pagePos(i, order) })
    return out
}
// where the island goes when the page it shows disappears: the shown page nearest to slot i in the page order (the
// next one on a tie), -1 when none (page_registry.cpp nearestVisible)
function nearestSlot(i, shownSlots, order) {
    if (shownSlots.indexOf(i) >= 0 || shownSlots.length === 0)
        return shownSlots.length ? i : -1
    const at = pagePos(i, order)
    let best = -1, bestD = 1e9
    for (const s of shownSlots) {
        const p = pagePos(s, order), d = Math.abs(p - at)
        if (d < bestD || (d === bestD && p > at)) { best = s; bestD = d }
    }
    return best
}
// the expanded island's page ring: ONE entry per visible page, in the page order. The pager, the ‹ › arrows, the
// wheel and the dots all read this list, so dot i is page i. pageIds: the pager's ids (PageFocus order, "tray" for the
// drawer); cardById: id -> card; enabled / order: config.json pages.enabled / pages.order. A card-less page
// ("dz:<key>") stands for its empty state; several cards on one page (邮箱 inbox + code, 置物架 shelf + clips) are one
// page led by its primary card; pages not shown (slotShown: off, or nothing to show per PageRegistry.visiblePages)
// and cards 岛仔 has no page for (99) are not pages. visible: PageRegistry.visiblePages, null without a registry
function pageRing(pageIds, cardById, enabled, order, visible) {
    const bySlot = {}, out = []
    for (const id of pageIds) {
        const c = cardById[id] || null, s = slotOf(id, c)
        if (s !== 98 && !slotShown(s, enabled, visible || null))
            continue
        if (s >= 98) { out.push({ id: id, s: s }); continue }
        const prim = primaryKind(s)
        if (bySlot[s] === undefined) { bySlot[s] = out.length; out.push({ id: id, s: s }) }
        else if (prim !== "" && c && template(c) === prim) out[bySlot[s]].id = id
        else if (out[bySlot[s]].id.indexOf("dz:") === 0) out[bySlot[s]].id = id
    }
    return out.sort((a, b) => pagePos(a.s, order) - pagePos(b.s, order)).map(x => x.id)
}
// which ring entry shows pageId: itself, else the page of its slot (the code card of 邮箱 shows 邮箱), else, when its
// page is gone (nothing to show any more, or turned off), the nearest page still there (nearestSlot), else the first
function ringIndex(ring, pageId, cardById, order) {
    const i = ring.indexOf(pageId)
    if (i >= 0)
        return i
    const slotAt = id => slotOf(id, cardById[id] || null)
    const s = slotAt(pageId)
    const same = s < 98 ? ring.findIndex(id => slotAt(id) === s) : -1
    if (same >= 0 || s >= 98)
        return Math.max(0, same)
    const near = nearestSlot(s, ring.map(slotAt).filter(x => x < 98), order || null)
    return Math.max(0, near >= 0 ? ring.findIndex(id => slotAt(id) === near) : 0)
}
// one page turn: exactly one entry over, wrapping (daozai src/app.rs:2808 navigate_page)
function ringStep(n, index, d) {
    return n > 0 ? ((index + (d < 0 ? -1 : 1)) % n + n) % n : 0
}
// what a page's dot / dock icon shows: its name and its icon from the page registry above ("dz:<key>" = 岛仔's own
// glyph, daozai src/paint.rs:689 page_shortcut_icon; any other string = an HxUi icon name)
function pageFace(id, c) {
    const s = slotOf(id, c)
    if (s === 98)
        return { id: id, name: "托盘", icon: "dz:tray" }
    const p = s < daozaiPages.length ? daozaiPages[s] : null
    return p ? { id: id, name: p.name, icon: p.icon || ("dz:" + p.key) } : { id: id, name: "", icon: "dz:" }
}
// the card a page leads with when several feed it (邮箱: the inbox before the code; 置物架: the shelf before the clips)
function primaryKind(slot) {
    return slot === 5 ? "notify" : slot === 3 ? "shelf" : ""
}
