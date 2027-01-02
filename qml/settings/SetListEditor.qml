// SetListEditor: a list of strings edited in place: each entry with a remove button, a field and 添加 at the end.
// changed(list) with the whole new list (the caller writes it).
//   SetListEditor { items: s.val("providers.agenda.ics", []); placeholder: "~/cal.ics"; onEdited: list => s.put(...) }
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import HxUi

ColumnLayout {
    id: root
    property var items: []
    property string placeholder: ""
    property string addText: "添加"
    signal edited(var list)
    readonly property var list: Array.isArray(items) ? items : (items ? [items] : [])
    spacing: Theme.space2
    Repeater {
        model: root.list
        RowLayout {
            required property string modelData
            required property int index
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; text: parent.modelData; elide: Text.ElideMiddle; color: Theme.textPrimary; font.pixelSize: Theme.fontSmall }
            IconButton {
                iconName: "x"; tip: "移除"
                onClicked: { const l = root.list.slice(); l.splice(parent.index, 1); root.edited(l) }
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        TextField { id: field; Layout.fillWidth: true; size: "sm"; placeholderText: root.placeholder; onAccepted: add.clicked() }
        Button {
            id: add
            size: "sm"; text: root.addText; enabled: field.text.trim() !== ""
            onClicked: { const t = field.text.trim(); if (t === "" || root.list.indexOf(t) >= 0) return; root.edited(root.list.concat([t])); field.text = "" }
        }
    }
}
