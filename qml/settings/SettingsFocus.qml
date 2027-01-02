// 专注与健康: the focus timer and the water / sitting reminders, all read by AgendaProvider (providers.agenda.*,
// rebuilt live on a change): focus_work_min / focus_break_min, water_enabled / water_interval_min / water_goal (cups) /
// water_from / water_to ("HH:MM"), sit_enabled / sit_min, nap_quiet / nap_from / nap_to (minutes after midnight).
import QtQuick
import HxUi

Page {
    id: pg
    required property var s
    title: "专注与健康"
    function minutesOf(t, d) { const m = /^(\d{1,2}):(\d{2})/.exec(String(t || "")); return m ? +m[1] * 60 + +m[2] : d }
    function hhmm(m) { const h = Math.floor(m / 60), mm = m % 60; return (h < 10 ? "0" : "") + h + ":" + (mm < 10 ? "0" : "") + mm }
    readonly property bool water: pg.s.val("providers.agenda.water_enabled", false)
    readonly property bool sit: pg.s.val("providers.agenda.sit_enabled", false)
    SettingsGroup {
        visible: pg.s.moduleOn("focus")
        title: "专注"
        SettingRow {
            title: "专注时长"
            Slider { implicitWidth: 220; from: 5; to: 120; stepSize: 5; showValue: true; suffix: " 分钟"; value: pg.s.val("providers.agenda.focus_work_min", 25); onMoved: pg.s.put("providers.agenda.focus_work_min", value) }
        }
        SettingRow {
            title: "休息时长"
            Slider { implicitWidth: 220; from: 1; to: 30; stepSize: 1; showValue: true; suffix: " 分钟"; value: pg.s.val("providers.agenda.focus_break_min", 5); onMoved: pg.s.put("providers.agenda.focus_break_min", value) }
        }
    }
    SettingsGroup {
        visible: pg.s.moduleOn("health")
        title: "喝水"
        SettingRow {
            title: "喝水提醒"; text: "喝水后重新计时；达标后停止提醒"
            ToggleSwitch { checked: pg.water; onToggled: pg.s.put("providers.agenda.water_enabled", checked) }
        }
        SettingRow {
            visible: pg.water
            title: "提醒间隔"
            Slider { implicitWidth: 220; from: 10; to: 240; stepSize: 5; showValue: true; suffix: " 分钟"; value: pg.s.val("providers.agenda.water_interval_min", 40); onMoved: pg.s.put("providers.agenda.water_interval_min", value) }
        }
        SettingRow {
            visible: pg.water
            title: "每日目标"
            Slider { implicitWidth: 220; from: 1; to: 16; stepSize: 1; showValue: true; suffix: " 杯"; value: pg.s.val("providers.agenda.water_goal", 8); onMoved: pg.s.put("providers.agenda.water_goal", value) }
        }
        SettingRow {
            visible: pg.water || pg.sit
            title: "提醒时段"; text: "喝水和久坐只在这段时间内提醒"
            SetTime { minutes: pg.minutesOf(pg.s.val("providers.agenda.water_from", "09:00"), 540); onCommitted: m => pg.s.put("providers.agenda.water_from", pg.hhmm(m)) }
            Text { text: "至"; color: Theme.textSecondary; font.pixelSize: Theme.fontSmall }
            SetTime { minutes: pg.minutesOf(pg.s.val("providers.agenda.water_to", "22:00"), 1320); onCommitted: m => pg.s.put("providers.agenda.water_to", pg.hhmm(m)) }
        }
    }
    SettingsGroup {
        visible: pg.s.moduleOn("health")
        title: "久坐与午休"
        SettingRow {
            title: "久坐提醒"; text: "提醒后重新计时"
            ToggleSwitch { checked: pg.sit; onToggled: pg.s.put("providers.agenda.sit_enabled", checked) }
        }
        SettingRow {
            visible: pg.sit
            title: "久坐时长"
            Slider { implicitWidth: 220; from: 15; to: 180; stepSize: 5; showValue: true; suffix: " 分钟"; value: pg.s.val("providers.agenda.sit_min", 60); onMoved: pg.s.put("providers.agenda.sit_min", value) }
        }
        SettingRow {
            title: "午休不提醒"; text: "午休时间内喝水和久坐都不弹提醒"
            ToggleSwitch { checked: pg.s.val("providers.agenda.nap_quiet", true); onToggled: pg.s.put("providers.agenda.nap_quiet", checked) }
        }
        SettingRow {
            visible: pg.s.val("providers.agenda.nap_quiet", true)
            title: "午休时间"
            SetTime { minutes: pg.s.val("providers.agenda.nap_from", 720); onCommitted: m => pg.s.put("providers.agenda.nap_from", m) }
            Text { text: "至"; color: Theme.textSecondary; font.pixelSize: Theme.fontSmall }
            SetTime { minutes: pg.s.val("providers.agenda.nap_to", 810); onCommitted: m => pg.s.put("providers.agenda.nap_to", m) }
        }
    }
}
