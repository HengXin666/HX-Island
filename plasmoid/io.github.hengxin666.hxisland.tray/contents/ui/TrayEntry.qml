// One StatusNotifierItem as the widget sees it: the tray model's roles under plain names. Delegate of an
// Instantiator over SystemTray.StatusNotifierModel; its bindings follow every change of the item
import QtQuick
import org.kde.plasma.core as PlasmaCore

QtObject {
    required property var model
    required property int index
    readonly property string address: model.DataEngineSource ?? ""
    readonly property string itemId: model.Id || address
    readonly property string title: model.Title || model.ToolTipTitle || model.Id || ""
    readonly property string subtitle: {
        const t = model.ToolTipTitle && model.ToolTipTitle !== title ? model.ToolTipTitle : "";
        const s = model.ToolTipSubTitle ?? "";
        return t && s ? t + "\n" + s : t || s;
    }
    readonly property int status: model.Status ?? 0
    readonly property bool itemIsMenu: model.ItemIsMenu ?? false
    // as Plasma's own tray picks it
    readonly property var icon: {
        if (status === PlasmaCore.Types.NeedsAttentionStatus) {
            if (model.AttentionIcon)
                return model.AttentionIcon;
            if (model.AttentionIconName)
                return model.AttentionIconName;
        }
        return model.Icon || model.IconName || "";
    }
}
