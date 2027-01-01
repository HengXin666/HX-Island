// 消息提醒 (daozai src/extras.rs tab 6). 系统状态 / 输入法切换提示 / 蓝牙设备连接 map to providers.osd; the rest is kept in
// notify.*. 聊天软件 on Linux comes from KDE notifications (providers.notify), so the per-app rows are its switches.
import QtQuick
import QtQuick.Layouts

SetSection {
    id: sec
    readonly property bool master: sec.s.val("notify.enabled", true)
    readonly property bool osd: sec.s.val("providers.osd.enabled", true)
    SetLabel { text: "提醒" }
    SetCard {
        SetRow { title: "提醒总开关"; description: "关闭后饮水、专注、待办及聊天软件提醒都不显示"; checked: sec.master; onToggled: v => sec.s.put("notify.enabled", v) }
        SetSeparator {}
        SetControlRow {
            enabled: sec.master
            title: "提醒方式"
            SetSegmented { itemWidth: 96; value: sec.s.val("notify.system", true); options: [{ value: false, label: "仅岛上" }, { value: true, label: "加系统通知" }]; onPicked: v => sec.s.put("notify.system", v) }
        }
        SetRow { enabled: sec.master; title: "播放提示音"; description: "发送系统通知时播放声音"; checked: sec.s.val("notify.sound", false); onToggled: v => sec.s.put("notify.sound", v) }
        SetSeparator {}
        SetRow { enabled: sec.master; title: "消息亮光"; description: "来消息时，一束光沿岛的轮廓滑过一次"; checked: sec.s.val("notify.glow", true); onToggled: v => sec.s.put("notify.glow", v) }
    }
    SetLabel { text: "系统通知" }
    SetCard {
        SetRow { title: "通知横幅"; description: "每条桌面通知从岛上垂下, 显示应用、标题、完整正文、图片和操作按钮"; checked: sec.s.val("providers.notify.banner", true); onToggled: v => sec.s.put("providers.notify.banner", v) }
        SetRow { indent: 22; title: "勿扰"; description: "只有紧急通知弹出横幅, 其余只进消息页; Plasma 的勿扰也会被遵守"; checked: sec.s.val("providers.notify.dnd", false); onToggled: v => sec.s.put("providers.notify.dnd", v) }
        SetSeparator {}
        SetRow { title: "接管系统通知"; description: "通知服务名空闲时由岛来当通知服务 (操作按钮直接回给应用)。需要先在 Plasma 里关掉通知弹窗, 否则岛只做镜像, 两边都会显示"; checked: sec.s.val("providers.notify.takeover", false); onToggled: v => sec.s.put("providers.notify.takeover", v) }
    }
    SetLabel { text: "系统提示" }
    SetCard {
        SetRow { title: "系统状态"; description: "音量、充电、网络和键盘状态"; checked: sec.osd; onToggled: v => sec.s.put("providers.osd.enabled", v) }
        SetRow { enabled: sec.osd; indent: 22; title: "输入法切换提示"; description: "切换中英文或输入语言时，在岛上显示短提示"; checked: sec.s.val("providers.osd.input_method", true); onToggled: v => sec.s.put("providers.osd.input_method", v) }
        SetSeparator {}
        SetRow { title: "蓝牙设备连接"; description: "连接与断开时提醒"; checked: sec.s.val("providers.osd.bluetooth", true); onToggled: v => sec.s.put("providers.osd.bluetooth", v) }
    }
    SetLabel { text: "聊天软件" }
    SetCard {
        SetRow { title: "微信"; description: "根据任务栏闪动提醒，不读取联系人或聊天正文"; checked: sec.s.val("notify.apps.wechat", false); onToggled: v => sec.s.put("notify.apps.wechat", v) }
        SetSeparator {}
        SetRow { title: "企业微信"; checked: sec.s.val("notify.apps.wecom", false); onToggled: v => sec.s.put("notify.apps.wecom", v) }
        SetRow { title: "飞书"; checked: sec.s.val("notify.apps.feishu", false); onToggled: v => sec.s.put("notify.apps.feishu", v) }
        SetRow { title: "钉钉"; checked: sec.s.val("notify.apps.dingtalk", false); onToggled: v => sec.s.put("notify.apps.dingtalk", v) }
        SetHint { text: "企业微信、飞书、钉钉需在客户端开启任务栏闪动；点击提醒打开对应窗口。" }
        SetSeparator {}
        Item {
            Layout.fillWidth: true
            implicitHeight: 36
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                SetText { px: 13; text: "QQ 与其他应用" }
                SetText { px: 11.5; color: SetPal.rowDesc; text: sec.s.val("providers.notify.enabled", true) ? "已接入系统通知" : "尚未连接" }
            }
            SetButton { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: "连接…"; onClicked: sec.s.put("providers.notify.enabled", true) }
        }
        SetRow { indent: 22; title: "显示通知正文"; description: "适用于 QQ、系统通知和本机接入；屏幕共享时建议关闭"; checked: sec.s.val("notify.show_body", false); onToggled: v => sec.s.put("notify.show_body", v) }
        SetControlRow {
            title: "外部通知时长"
            SetSegmented { itemWidth: 62; value: sec.s.val("notify.linger_s", 4.5); options: [{ value: 4.5, label: "4.5 秒" }, { value: 8, label: "8 秒" }, { value: 12, label: "12 秒" }]; onPicked: v => sec.s.put("notify.linger_s", v) }
        }
    }
}
