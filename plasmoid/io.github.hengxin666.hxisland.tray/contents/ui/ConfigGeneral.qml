// Settings: how many used items sit on the panel, and per item Auto (by use), Pinned (always on the panel, in pin
// order) or Hidden (nowhere). Lists the items in the tray now plus any pinned or hidden one that is not running
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM
import org.kde.plasma.private.systemtray as SystemTray

KCM.SimpleKCM {
    id: page
    property alias cfg_inlineCount: count.value
    property var cfg_pinned: []
    property var cfg_hidden: []
    property int cfg_inlineCountDefault
    property var cfg_pinnedDefault
    property var cfg_hiddenDefault

    // [{ itemId, title, icon }] of the running items, then remembered ids with no item
    property var rows: []
    function rebuild() {
        const out = [];
        for (let i = 0; i < running.count; ++i) {
            const o = running.objectAt(i);
            if (o && !out.some(r => r.itemId === o.itemId))
                out.push({ itemId: o.itemId, title: o.title, icon: o.icon });
        }
        out.sort((a, b) => String(a.title).localeCompare(String(b.title)));
        for (const id of cfg_pinned.concat(cfg_hidden))
            if (!out.some(r => r.itemId === id))
                out.push({ itemId: id, title: id, icon: "" });
        rows = out;
    }
    function modeOf(id) {
        return cfg_pinned.indexOf(id) >= 0 ? 1 : cfg_hidden.indexOf(id) >= 0 ? 2 : 0;
    }
    function setMode(id, mode) {
        const pinned = cfg_pinned.filter(x => x !== id);
        const hidden = cfg_hidden.filter(x => x !== id);
        if (mode === 1)
            pinned.push(id);
        else if (mode === 2)
            hidden.push(id);
        cfg_pinned = pinned;
        cfg_hidden = hidden;
    }

    Instantiator {
        id: running
        model: SystemTray.StatusNotifierModel {}
        delegate: TrayEntry {}
        onObjectAdded: Qt.callLater(page.rebuild)
        onObjectRemoved: Qt.callLater(page.rebuild)
    }

    Kirigami.FormLayout {
        QQC2.SpinBox {
            id: count
            Kirigami.FormData.label: i18n("面板上按使用次数显示:")
            from: 0
            to: 12
            textFromValue: v => i18np("%1 个图标", "%1 个图标", v)
            valueFromText: t => parseInt(t)
        }
        QQC2.Label {
            Layout.maximumWidth: Kirigami.Units.gridUnit * 22
            wrapMode: Text.WordWrap
            text: i18n("固定的图标总在面板上, 不占这个数; 其余按最近用得多少排, 两周前的一次只算半次")
            opacity: 0.7
        }
        Item {
            Kirigami.FormData.isSection: true
        }
        ColumnLayout {
            Kirigami.FormData.label: i18n("各个图标:")
            Kirigami.FormData.labelAlignment: Qt.AlignTop
            spacing: Kirigami.Units.smallSpacing
            Repeater {
                model: page.rows
                RowLayout {
                    required property var modelData
                    spacing: Kirigami.Units.largeSpacing
                    Kirigami.Icon {
                        Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
                        Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
                        source: modelData.icon || "application-x-executable"
                        opacity: modelData.icon ? 1 : 0.4
                    }
                    QQC2.Label {
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 12
                        text: modelData.title
                        elide: Text.ElideRight
                    }
                    QQC2.ComboBox {
                        model: [i18n("按使用次数"), i18n("固定在面板"), i18n("隐藏")]
                        currentIndex: page.modeOf(modelData.itemId)
                        onActivated: i => page.setMode(modelData.itemId, i)
                    }
                }
            }
            QQC2.Label {
                visible: page.rows.length === 0
                text: i18n("托盘里现在没有图标")
                opacity: 0.7
            }
        }
    }
}
