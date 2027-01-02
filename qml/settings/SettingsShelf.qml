// 置物架 (only while the page is on; 页面管理 turns the page, the shelf + clip providers and the drop zone off together):
// 记录剪贴板 = providers.clip.enabled (ClipProvider made / removed live).
import QtQuick
import HxUi

Page {
    id: pg
    required property var s
    title: "置物架"
    subtitle: "把文件拖到屏幕顶部的岛上即可暂存"
    SettingsGroup {
        SettingRow {
            title: "记录剪贴板"; text: "在置物架的「剪贴板」里查看最近复制的文字，点一下再次复制"
            ToggleSwitch { checked: pg.s.val("providers.clip.enabled", true); onToggled: pg.s.put("providers.clip.enabled", checked) }
        }
    }
}
