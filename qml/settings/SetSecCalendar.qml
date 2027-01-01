// 日程 (daozai src/extras.rs tab 8). 会议提前 = providers.agenda.meeting_lead_min; 日历账号 lists the ics files /
// CalDAV url the agenda provider reads.
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    readonly property bool on: sec.s.moduleOn("calendar")
    readonly property var ics: sec.s.val("providers.agenda.ics", [])
    readonly property string caldav: sec.s.val("providers.agenda.caldav_url", "")
    SetFeatureHeader { icon: "calendar"; name: "日程"; description: "月历、邮件邀请与工作日程"; on: sec.on; onOpen: sec.s.openPage("calendar"); onEnable: sec.s.setModule("calendar", true) }
    SetLabel { text: "设置"; enabled: sec.on }
    SetCard {
        enabled: sec.on
        SetRow { title: "自动同步"; description: "每 5 分钟更新日程；关闭后可点「立即同步」"; checked: sec.s.val("calendar.auto_sync", true); onToggled: v => sec.s.put("calendar.auto_sync", v) }
        SetSeparator {}
        SetControlRow {
            title: "会议提前"
            SetSegmented { itemWidth: 62; value: sec.s.val("providers.agenda.meeting_lead_min", 5); options: [{ value: 5, label: "5 分钟" }, { value: 15, label: "15 分钟" }, { value: 30, label: "30 分钟" }]; onPicked: v => sec.s.put("providers.agenda.meeting_lead_min", v) }
        }
        SetHint { text: "与邮件中的会议邀请共用提醒，同一场会议只提醒一次。" }
    }
    SetLabel { text: "日历账号"; enabled: sec.on }
    SetCard {
        enabled: sec.on
        SetText {
            Layout.fillWidth: true; px: 12; color: SetPal.rowDesc; wrapMode: Text.Wrap
            text: sec.ics.length === 0 && sec.caldav === "" ? "还没有连接日历。添加飞书、钉钉等日历，或导入 .ics 文件。"
                : [sec.caldav].concat(Array.isArray(sec.ics) ? sec.ics : [sec.ics]).filter(x => x !== "").join("\n")
        }
        Row {
            spacing: 8
            SetButton { text: "＋ 添加日历" }
            SetButton { text: "导入 .ics 文件" }
        }
    }
}
