// VoiceCard: recording (wxv hold-to-talk). Big waveform from `level`, recognised text as value, stop / cancel.
//   VoiceCard { card: model; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

Card {
    id: root
    property var card
    property QtObject hub
    variant: "outline"
    padding: Theme.space4
    spacing: Theme.space3

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.space3
        CardHeader {
            card: root.card
            showOpen: false
        }
        Badge {
            visible: root.card.active
            text: "录音中"
            tone: "danger"
            dot: true
        }
    }
    Waveform {
        Layout.alignment: Qt.AlignHCenter
        level: root.card.level || 0
        active: root.card.active
        bars: 21
        barWidth: 4
        maxHeight: 36
    }
    Text {
        visible: text.length > 0
        Layout.fillWidth: true
        text: root.card.value || ""
        color: Theme.foreground
        font.pixelSize: Theme.fontBody
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }
    ActionRow {
        Layout.fillWidth: true
        actions: root.card.actions || []
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
}
