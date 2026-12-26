// CardDelegate: picks the card template from `kind` (voice cards by provider), see docs/contract.md.
//   Repeater { model: Hub; delegate: CardDelegate { hub: Hub } }
import QtQuick
import QtQuick.Layouts

Loader {
    id: root
    required property var model
    required property int index
    property QtObject hub
    Layout.fillWidth: true
    readonly property string template: model.provider === "voice" ? "voice" : model.kind // islandcore also sends kind "voice"

    sourceComponent: template === "media" ? media
                   : template === "toggle" ? toggle
                   : template === "approval" ? approval
                   : template === "progress" ? progress
                   : template === "reminder" ? reminder
                   : template === "voice" ? voice
                   : stat

    Component { id: media; MediaCard { card: root.model; hub: root.hub } }
    Component { id: toggle; ToggleCard { card: root.model; hub: root.hub } }
    Component { id: approval; ApprovalCard { card: root.model; hub: root.hub } }
    Component { id: progress; ProgressCard { card: root.model; hub: root.hub } }
    Component { id: reminder; ReminderCard { card: root.model; hub: root.hub } }
    Component { id: voice; VoiceCard { card: root.model; hub: root.hub } }
    Component { id: stat; StatCard { card: root.model; hub: root.hub } }
}
