// 外观 (daozai src/extras.rs:4086-4180). HX-Island draws only 经典 (BASELINE §5: no skin plugins, no mascot), so 皮肤
// offers 经典 alone and 岛仔吉祥物 is left out; 形状 / 大小 / 极简刘海 are kept in appearance.* for the frame lane.
import QtQuick

SetSection {
    id: sec
    SetLabel { text: "岛体外观" }
    SetCard {
        SetControlRow {
            title: "皮肤"
            SetSegmented { itemWidth: 64; value: "classic"; options: [{ value: "classic", label: "经典" }] }
        }
        SetHint { text: "纯黑岛体，与屏幕刘海融为一体，资源占用最低。" }
        SetSeparator {}
        SetControlRow {
            title: "形状"
            SetSegmented { itemWidth: 64; value: sec.s.val("appearance.shape", "notch"); options: [{ value: "notch", label: "刘海" }, { value: "capsule", label: "胶囊" }]; onPicked: v => sec.s.put("appearance.shape", v) }
        }
        SetHint { text: sec.s.val("appearance.shape", "notch") === "notch" ? "贴着屏幕顶边，顶部两侧向外柔和过渡，像屏幕刘海。" : "与屏幕顶边留出间隙，四角圆润，像一颗悬浮的胶囊。" }
        SetSeparator {}
        SetControlRow {
            title: "大小"
            SetSlider { enabled: false; from: 80; to: 140; step: 5; value: sec.s.val("appearance.size", 100); suffix: "%"; onMoved: v => sec.s.put("appearance.size", v) }
            SetButton { text: "恢复默认"; enabled: sec.s.val("appearance.size", 100) !== 100; onClicked: sec.s.put("appearance.size", null) }
        }
        SetHint { text: "大小暂未支持，岛体按 100% 绘制。" }
    }
    SetLabel { text: "岛体显示" }
    SetCard {
        SetRow { enabled: false; title: "极简刘海"; description: "暂未支持。收起时显示一条细线"; checked: sec.s.val("appearance.minimal", false); onToggled: v => sec.s.put("appearance.minimal", v) }
    }
}
