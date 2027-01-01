// workbench.js: the workbench page's small sums (WorkbenchPage and its sections): which section opens, which cards
// feed each section, the times and sizes its rows print.
.pragma library

// the sections in the order of the page's switch: id, label on the switch, the two-colour page name and its accent.
// The island is black in both themes, so the accents are 岛仔's fixed ones (daozai src/theme.rs LINK_SOFT, GREEN,
// YELLOW; the purple of the AI page), like island.js pageDefs
const sections = [
    { id: "agenda", label: "日程", title: ["今日", "日程"], accent: "#5aa9ff" },
    { id: "todo", label: "待办", title: ["待办", "清单"], accent: "#30d158" },
    { id: "inbox", label: "消息", title: ["通知", "消息"], accent: "#ffc43d" },
    { id: "shelf", label: "置物架", title: ["置物", "架"], accent: "#a970ff" },
    { id: "clip", label: "剪贴板", title: ["剪贴", "板"], accent: "#a970ff" }
]

function section(id) {
    return sections.find(s => s.id === id) || sections[0]
}

// the section the user last picked, kept while the app runs (the page is made again at every opening)
let picked = ""

// the cards the page reads, by what they are (island.js template kinds); several notify / otp cards are possible
function feed(cards) {
    const f = { agenda: null, inbox: [], otp: [], shelf: null, clip: null }
    for (const c of cards || []) {
        if (!c)
            continue
        if (c.kind === "agenda" && !f.agenda)
            f.agenda = c
        else if (c.kind === "notify")
            f.inbox.push(c)
        else if (c.kind === "otp")
            f.otp.push(c)
        else if (c.kind === "shelf" && !f.shelf)
            f.shelf = c
        else if (c.kind === "clip" && !f.clip)
            f.clip = c
    }
    return f
}

function unread(f) {
    return f.inbox.reduce((n, c) => n + (parseInt(c.value || "0") || 0), 0)
}

// the agenda's rows of one kind ("event" or "todo")
function rows(agenda, kind) {
    const items = agenda && agenda.detail ? agenda.detail.items || [] : []
    return items.filter(r => r.kind === kind)
}

// the event on now, else the next one to come: the agenda section's big time
function heroEvent(events) {
    const now = events.find(r => r.state === "now")
    return now || events.find(r => r.state === "next" || r.state === "later") || null
}

// where the page opens: a code waiting wins, then a meeting on now or within 30 minutes, then the user's last pick,
// then open todos, unread messages, files on the shelf; the agenda when nothing is going on
function opening(f, clock) {
    if (f.otp.length)
        return "inbox"
    const hero = heroEvent(rows(f.agenda, "event"))
    if (hero && (hero.state === "now" || minutesTo(hero, clock) >= 0 && minutesTo(hero, clock) <= 30))
        return "agenda"
    if (picked !== "")
        return picked
    if (rows(f.agenda, "todo").some(r => !r.done))
        return "todo"
    if (unread(f) > 0)
        return "inbox"
    if (f.shelf && (f.shelf.items || []).length)
        return "shelf"
    return "agenda"
}

// minutes until a row starts, -1 when unknown or started (= agenda.js minutesTo)
function minutesTo(row, clock) {
    if (!row)
        return -1
    if (row.startAt > 0)
        return row.startAt > clock ? Math.ceil((row.startAt - clock) / 60000) : -1
    return row.inMin >= 0 ? row.inMin : -1
}

// "刚刚", "12 分钟前", "09:41" today, "昨天", "1月4日"
function ago(at, clock) {
    if (!at)
        return ""
    const s = Math.max(0, Math.round((clock - at) / 1000))
    if (s < 60)
        return "刚刚"
    if (s < 3600)
        return Math.floor(s / 60) + " 分钟前"
    const d = new Date(at), today = new Date(clock)
    if (d.toDateString() === today.toDateString())
        return String(d.getHours()).padStart(2, "0") + ":" + String(d.getMinutes()).padStart(2, "0")
    const yesterday = new Date(today.getFullYear(), today.getMonth(), today.getDate() - 1)
    if (d.toDateString() === yesterday.toDateString())
        return "昨天"
    return (d.getMonth() + 1) + "月" + d.getDate() + "日"
}

// a clip row's time: 09:34 today, 昨天, 1/3
function clock(ms, now) {
    if (!ms)
        return ""
    const t = new Date(ms), n = new Date(now)
    const day = d => new Date(d.getFullYear(), d.getMonth(), d.getDate()).getTime()
    const days = Math.round((day(n) - day(t)) / 86400000)
    if (days <= 0)
        return String(t.getHours()).padStart(2, "0") + ":" + String(t.getMinutes()).padStart(2, "0")
    return days === 1 ? "昨天" : (t.getMonth() + 1) + "/" + t.getDate()
}

// 1258291 -> "1.2 MB"; a missing file says so, a folder says 文件夹
function sizeText(item) {
    if (item.exists === false)
        return "已移动"
    const b = item.size === undefined ? -1 : Number(item.size)
    if (b < 0)
        return item.icon === "folder" ? "文件夹" : ""
    const units = ["B", "KB", "MB", "GB", "TB"]
    let v = b, u = 0
    while (v >= 1024 && u < units.length - 1) {
        v /= 1024
        ++u
    }
    return (u === 0 || v >= 10 ? Math.round(v) : v.toFixed(1)) + " " + units[u]
}

// the extension badge's colour, as a file manager tints a PDF or a sheet; others stay neutral
function badgeColor(ext) {
    if (ext === "PDF")
        return "#e5484d"
    if (["DOC", "DOCX", "ODT", "RTF"].indexOf(ext) >= 0)
        return "#3e7bfa"
    if (["XLS", "XLSX", "ODS", "CSV"].indexOf(ext) >= 0)
        return "#2f9e62"
    if (["PPT", "PPTX", "ODP", "KEY"].indexOf(ext) >= 0)
        return "#e8772e"
    if (["ZIP", "7Z", "RAR", "TAR", "GZ", "XZ", "ZST"].indexOf(ext) >= 0)
        return "#8b6cf0"
    return "#3a3a3c"
}

// 12345 -> "12,345"; past 9999 the big number reads "1.2万" so it never pushes its caption out
function big(n) {
    const v = Number(n) || 0
    if (v >= 10000)
        return (v / 10000).toFixed(v >= 100000 ? 0 : 1) + "万"
    return String(v)
}

// the agenda's month grid, as 岛仔's calendar: the weeks of `day`'s month, Monday first, days of the months around
// it dimmed, `day` marked. 5 or 6 rows of 7.
function monthGrid(day) {
    const y = day.getFullYear(), m = day.getMonth()
    const first = new Date(y, m, 1)
    const lead = (first.getDay() + 6) % 7 // Mondays first
    const days = new Date(y, m + 1, 0).getDate()
    const rows = Math.ceil((lead + days) / 7)
    const cells = []
    for (let i = 0; i < rows * 7; i++) {
        const d = new Date(y, m, 1 - lead + i)
        cells.push({ n: d.getDate(), inMonth: d.getMonth() === m, today: d.getMonth() === m && d.getDate() === day.getDate() })
    }
    return { rows: rows, cells: cells }
}

// "11月1日" for the calendar's 今天 line
function dayLabel(day) {
    return (day.getMonth() + 1) + "月" + day.getDate() + "日"
}
