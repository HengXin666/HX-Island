// 专注与健康 (daozai src/extras.rs tabs 2+3). Live: 专注 / 休息 minutes (providers.agenda.focus_work_min /
// focus_break_min), 喝水提醒 (water_enabled, water_interval_min, water_goal in cups of 每次记录 ml, water_from / water_to);
// 久坐提醒 (sit_enabled, sit_min) and 午休不提醒 (nap_quiet, nap_from / nap_to in minutes of the day), all read by the
// agenda provider (#119).
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    readonly property bool focusOn: sec.s.moduleOn("focus")
    readonly property bool healthOn: sec.s.moduleOn("health")
    readonly property int cup: sec.s.val("providers.agenda.water_cup_ml", 250)
    function hourOf(t, d) { const m = /^(\d+)/.exec(String(t || "")); return m ? parseInt(m[1]) : d }
    function hh(h) { return (h < 10 ? "0" : "") + h + ":00" }
    function clock(m) { const h = Math.floor(m / 60), mm = m % 60; return (h < 10 ? "0" : "") + h + ":" + (mm < 10 ? "0" : "") + mm }
    component StepRow: Item {
        id: sr
        property string title
        default property alias control: holder.data
        Layout.fillWidth: true
        implicitHeight: 30
        SetText { anchors.verticalCenter: parent.verticalCenter; px: 12.5; text: sr.title }
        Item { id: holder; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; width: childrenRect.width; height: 28 }
    }
    SetFeatureHeader { icon: "focus"; name: "专注"; description: "番茄钟与休息计时"; on: sec.focusOn; onOpen: sec.s.openPage("focus"); onEnable: sec.s.setModule("focus", true) }
    SetCard {
        enabled: sec.focusOn
        StepRow { title: "专注"; SetStepper { from: 1; to: 180; suffix: " 分钟"; value: sec.s.val("providers.agenda.focus_work_min", 25); onMoved: v => sec.s.put("providers.agenda.focus_work_min", v) } }
        SetSeparator {}
        StepRow { title: "休息"; SetStepper { from: 1; to: 60; suffix: " 分钟"; value: sec.s.val("providers.agenda.focus_break_min", 5); onMoved: v => sec.s.put("providers.agenda.focus_break_min", v) } }
        SetHint { text: "调整后从下一阶段开始生效。" }
    }
    Item { implicitHeight: 8 }
    SetFeatureHeader { icon: "health"; name: "健康"; description: "喝水与久坐提醒"; on: sec.healthOn; onOpen: sec.s.openPage("health"); onEnable: sec.s.setModule("health", true) }
    SetCard {
        enabled: sec.healthOn
        SetRow { title: "喝水提醒"; description: "确认或喝水后重新计时；达标后停止提醒"; checked: sec.s.val("providers.agenda.water_enabled", false); onToggled: v => sec.s.put("providers.agenda.water_enabled", v) }
        StepRow { title: "提醒间隔"; SetStepper { from: 10; to: 240; step: 5; suffix: " 分钟"; value: sec.s.val("providers.agenda.water_interval_min", 40); onMoved: v => sec.s.put("providers.agenda.water_interval_min", v) } }
        StepRow { title: "每次记录"; SetStepper { from: 50; to: 1000; step: 50; suffix: " ml"; value: sec.cup; onMoved: v => sec.s.put("providers.agenda.water_cup_ml", v) } }
        StepRow { title: "每日目标"; SetStepper { from: sec.cup; to: 6000; step: sec.cup; suffix: " ml"; value: sec.s.val("providers.agenda.water_goal", 8) * sec.cup; onMoved: v => sec.s.put("providers.agenda.water_goal", Math.max(1, Math.round(v / sec.cup))) } }
        SetSeparator {}
        SetRow { title: "久坐提醒"; description: "提醒后重新计时；提醒时段内每隔「久坐时长」提醒一次"; checked: sec.s.val("providers.agenda.sit_enabled", false); onToggled: v => sec.s.put("providers.agenda.sit_enabled", v) }
        StepRow { enabled: sec.s.val("providers.agenda.sit_enabled", false); title: "久坐时长"; SetStepper { from: 15; to: 180; step: 5; suffix: " 分钟"; value: sec.s.val("providers.agenda.sit_min", 60); onMoved: v => sec.s.put("providers.agenda.sit_min", v) } }
        SetSeparator {}
        StepRow {
            title: "提醒时段"
            Row {
                spacing: 8
                SetStepper { fieldWidth: 48; from: 0; to: 23; suffix: " 时"; value: sec.hourOf(sec.s.val("providers.agenda.water_from", "09:00"), 9); onMoved: v => sec.s.put("providers.agenda.water_from", sec.hh(v)) }
                SetText { anchors.verticalCenter: parent.verticalCenter; px: 12.5; text: "至" }
                SetStepper { fieldWidth: 48; from: 1; to: 24; suffix: " 时"; value: sec.hourOf(sec.s.val("providers.agenda.water_to", "22:00"), 22); onMoved: v => sec.s.put("providers.agenda.water_to", sec.hh(v)) }
            }
        }
        SetRow { title: "午休不提醒"; description: "午休时间内喝水和久坐都不弹提醒"; checked: sec.s.val("providers.agenda.nap_quiet", true); onToggled: v => sec.s.put("providers.agenda.nap_quiet", v) }
        StepRow {
            enabled: sec.s.val("providers.agenda.nap_quiet", true)
            title: "午休时间"
            Row {
                spacing: 8
                SetStepper { fieldWidth: 56; from: 0; to: 1439; step: 15; wrap: true; format: sec.clock; value: sec.s.val("providers.agenda.nap_from", 720); onMoved: v => sec.s.put("providers.agenda.nap_from", v) }
                SetText { anchors.verticalCenter: parent.verticalCenter; px: 12.5; text: "至" }
                SetStepper { fieldWidth: 56; from: 0; to: 1439; step: 15; wrap: true; format: sec.clock; value: sec.s.val("providers.agenda.nap_to", 810); onMoved: v => sec.s.put("providers.agenda.nap_to", v) }
            }
        }
        SetHint { text: "提醒时段和午休对喝水、久坐都生效；专注计时进行中不打扰，结束后再提醒。" }
    }
}
