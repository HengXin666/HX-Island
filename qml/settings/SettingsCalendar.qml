// 日程: AgendaProvider's meeting reminder lead (providers.agenda.meeting_lead_min) and calendar sources
// (providers.agenda.ics: .ics files or urls; caldav_url), rebuilt live on a change.
import QtQuick
import QtQuick.Layouts
import HxUi

Page {
    id: pg
    required property var s
    title: "日程"
    SettingsGroup {
        title: "提醒"
        SettingRow {
            title: "会议提前"; text: "同一场会议只提醒一次"
            SetChoice { model: ["5 分钟", "15 分钟", "30 分钟"]; values: [5, 15, 30]; value: pg.s.val("providers.agenda.meeting_lead_min", 5); onPicked: v => pg.s.put("providers.agenda.meeting_lead_min", v) }
        }
    }
    SettingsGroup {
        title: "日历来源"
        SettingRow {
            title: "CalDAV 地址"
            TextField {
                implicitWidth: 300; size: "sm"; placeholderText: "https://…/calendars/me/"
                text: pg.s.val("providers.agenda.caldav_url", "")
                onEditingFinished: if (text !== pg.s.val("providers.agenda.caldav_url", "")) pg.s.put("providers.agenda.caldav_url", text === "" ? null : text)
            }
        }
        SettingRow {
            title: ".ics 文件"; text: "本地日历文件，每个一行"
        }
        SetListEditor {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.space4; Layout.rightMargin: Theme.space4; Layout.bottomMargin: Theme.space3
            items: pg.s.val("providers.agenda.ics", [])
            placeholder: "~/calendar.ics"
            onEdited: list => pg.s.put("providers.agenda.ics", list.length ? list : null)
        }
    }
}
