// 邮箱 (daozai src/extras.rs tab 7). Live: 验证码高亮 (providers.notify.otp) and 验证码隐藏 (providers.notify.otp_hide_s),
// read by the notify provider, which finds codes in notifications. HX-Island has no IMAP source yet (BASELINE §5), so
// the mail-only rows (mail.*) and 添加邮箱 are greyed 暂未支持 (#119).
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    readonly property bool on: sec.s.moduleOn("mail")
    SetFeatureHeader { icon: "mail"; name: "邮箱"; description: "新邮件提醒与验证码；岛上歌词模式显示右侧图标"; on: sec.on; onOpen: sec.s.openPage("mail"); onEnable: sec.s.setModule("mail", true) }
    SetLabel { text: "设置"; enabled: sec.on }
    SetCard {
        enabled: sec.on
        SetRow { enabled: false; title: "仅提醒验证码邮件"; description: "暂未支持：还没有邮箱来源。所有邮箱共用。其他邮件静默收进列表，可随时查看。"; checked: sec.s.val("mail.codes_only", false); onToggled: v => sec.s.put("mail.codes_only", v) }
        SetSeparator {}
        SetRow { title: "验证码高亮"; description: "通知里识别到验证码时在岛上放大显示，点击即复制；关闭后按普通通知显示"; checked: sec.s.val("providers.notify.otp", true); onToggled: v => sec.s.put("providers.notify.otp", v) }
        SetSeparator {}
        SetRow { enabled: false; title: "避让时弹出验证码"; description: "暂未支持。自动避让时短暂显示新收到的验证码，点击即可复制"; checked: sec.s.val("mail.code_popup", false); onToggled: v => sec.s.put("mail.code_popup", v) }
        SetSeparator {}
        SetRow { enabled: false; title: "同步邮件操作到邮箱"; description: "暂未支持。已读、删除和恢复同步到邮箱；关闭时只整理岛仔里的记录，切换不会补交之前的操作"; checked: sec.s.val("mail.sync_actions", false); onToggled: v => sec.s.put("mail.sync_actions", v) }
        SetSeparator {}
        Item {
            Layout.fillWidth: true
            implicitHeight: 36
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                SetText { px: 13; text: "会议提前" }
                SetText { px: 11.5; color: SetPal.rowDesc; text: sec.s.val("providers.agenda.meeting_lead_min", 5) + " 分钟 · 与日程共用" }
            }
            SetButton { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: "在日程中设置 ›"; onClicked: sec.s.go("calendar") }
        }
        SetAdvanced {
            Item {
                Layout.fillWidth: true
                implicitHeight: 30
                SetText { anchors.verticalCenter: parent.verticalCenter; px: 12.5; text: "验证码隐藏" }
                SetStepper { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; from: 10; to: 600; step: 10; suffix: " 秒"; value: sec.s.val("providers.notify.otp_hide_s", 60); onMoved: v => sec.s.put("providers.notify.otp_hide_s", v) }
            }
        }
    }
    Item {
        Layout.fillWidth: true
        implicitHeight: 30
        enabled: sec.on
        opacity: !enabled && (!parent || parent.enabled) ? 0.45 : 1
        SetText { x: 9; anchors.verticalCenter: parent.verticalCenter; px: 12.5; color: SetPal.label; text: "邮箱账号" }
        SetButton { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; enabled: false; text: "＋ 添加邮箱" }
    }
    SetCard {
        enabled: sec.on
        SetText { Layout.fillWidth: true; px: 12; color: SetPal.rowDesc; wrapMode: Text.Wrap; text: "添加邮箱暂未支持：岛上还没有 IMAP 收信。验证码目前来自系统通知（邮件客户端的新邮件通知也算）。" }
    }
}
