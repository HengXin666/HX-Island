// The resident bar's clock (settings 通用 › 时间日期格式): text and when it next changes. Pure functions, no timers,
// so tests/tst_dz_clock.cpp runs them in a QJSEngine.
//   opts: { h12: bool (general.clock_12h), seconds: bool (general.show_seconds), period: "none"|"ampm"|"detail"
//           (general.period), date: "off"|"solar" (general.resident_date; 农历 is not done on Linux) }
.pragma library

function pad(n) { return n < 10 ? "0" + n : "" + n }

// 岛仔's detailed periods: 凌晨 0-5, 上午 6-10, 中午 11-12, 下午 13-17, 傍晚 18, 晚上 19-23
function periodText(h, mode) {
    if (mode === "ampm")
        return h < 12 ? "上午" : "下午"
    if (mode === "detail")
        return h < 6 ? "凌晨" : h < 11 ? "上午" : h < 13 ? "中午" : h < 18 ? "下午" : h < 19 ? "傍晚" : "晚上"
    return ""
}

function format(d, opts) {
    const o = opts || {}
    const h = d.getHours()
    let hh = o.h12 ? (h % 12 === 0 ? 12 : h % 12) : h
    let t = (o.h12 ? "" + hh : pad(hh)) + ":" + pad(d.getMinutes())
    if (o.seconds)
        t += ":" + pad(d.getSeconds())
    const p = periodText(h, o.period)
    if (p)
        t = p + " " + t
    if (o.date === "solar" || o.date === "both")
        t = (d.getMonth() + 1) + "月" + d.getDate() + "日 " + t
    return t
}

// ms until the shown text changes: the next whole second with seconds on, else the next whole minute (+ 20 ms so
// the timer lands after the boundary, never a hair before it and repeats the old minute)
function msToNext(d, seconds) {
    const ms = d.getMilliseconds()
    if (seconds)
        return 1000 - ms + 20
    return (60 - d.getSeconds()) * 1000 - ms + 20
}
