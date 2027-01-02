// 待办与置物 (daozai src/extras.rs tabs 4+5). 记录剪贴板 maps to providers.clip.enabled. CalDAV 待办 is greyed 暂未支持
// (#119): the agenda's CalDAV client reads events only (VEVENT), no VTODO, so tasks.caldav_* have no reader.
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    readonly property bool tasksOn: sec.s.moduleOn("tasks")
    readonly property bool shelfOn: sec.s.moduleOn("shelf")
    SetFeatureHeader { icon: "tasks"; name: "待办"; description: "任务清单与到期提醒"; on: sec.tasksOn; onOpen: sec.s.openPage("tasks"); onEnable: sec.s.setModule("tasks", true) }
    SetLabel { text: "CalDAV 待办"; enabled: sec.tasksOn }
    SetCard {
        enabled: sec.tasksOn
        SetRow { enabled: false; title: "同步待办"; description: "暂未支持。读取远端待办，在岛上标记为「只读」"; checked: sec.s.val("tasks.caldav_sync", false); onToggled: v => sec.s.put("tasks.caldav_sync", v) }
        SetRow { enabled: false; title: "自动同步待办"; description: "暂未支持。每 5 分钟更新一次，也可立即同步"; checked: sec.s.val("tasks.caldav_auto", true); onToggled: v => sec.s.put("tasks.caldav_auto", v) }
        SetSeparator {}
        SetText { Layout.fillWidth: true; px: 12; color: SetPal.rowDesc; wrapMode: Text.Wrap; text: "CalDAV 待办暂未支持：岛上的 CalDAV 只读日程（在「日程」里连接），待办只存在本机。" }
        SetButton { enabled: false; text: "连接待办专用账号" }
    }
    Item { implicitHeight: 8 }
    SetFeatureHeader { icon: "shelf"; name: "置物架"; description: "临时收纳文件与剪贴板"; on: sec.shelfOn; onOpen: sec.s.openPage("shelf"); onEnable: sec.s.setModule("shelf", true) }
    SetCard {
        enabled: sec.shelfOn
        SetText { Layout.fillWidth: true; px: 12; color: SetPal.rowDesc; text: "移除条目不会删除原文件" }
        SetSeparator {}
        SetRow { title: "记录剪贴板"; description: "在置物架的「剪贴板」里查看最近复制的文字，点一下再次复制"; checked: sec.s.val("providers.clip.enabled", true); onToggled: v => sec.s.put("providers.clip.enabled", v) }
        SetHint { text: "本机保存最近 30 条；密码管理器标记为敏感的内容不会记录。" }
        SetButton { text: "打开剪贴板"; onClicked: sec.s.openPage("shelf") }
    }
}
