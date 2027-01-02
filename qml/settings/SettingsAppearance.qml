// 外观与位置: the island's shape (Config::islandShape → hub.islandShape) and which screen it sits on
// (position.display → ScreenManager).
import QtQuick
import HxUi

Page {
    id: pg
    required property var s
    title: "外观与位置"
    SettingsGroup {
        title: "岛体"
        SettingRow {
            title: "形状"
            text: pg.s.val("appearance.shape", "notch") === "notch" ? "贴着屏幕顶边，两侧向外柔和过渡，像屏幕刘海" : "与顶边留出间隙，四角圆润，像一颗悬浮的胶囊"
            SetChoice { model: ["刘海", "胶囊"]; values: ["notch", "capsule"]; value: pg.s.val("appearance.shape", "notch"); onPicked: v => pg.s.put("appearance.shape", v) }
        }
    }
    SettingsGroup {
        title: "位置"
        SettingRow {
            title: "显示屏"
            SetChoice { model: ["跟随当前窗口", "固定在主屏"]; values: ["", "primary"]; value: pg.s.val("position.display", "") === "primary" ? "primary" : ""; onPicked: v => pg.s.put("position.display", v === "" ? null : v) }
        }
    }
}
