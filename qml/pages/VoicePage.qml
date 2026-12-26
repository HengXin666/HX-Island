// VoicePage: dictation in progress: red audio glyph and title, the words so far in white, a wide live level
// waveform, and the actions (完成 pill, 取消 label).
//   VoicePage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

ColumnLayout {
    id: root
    property var card
    property QtObject hub
    spacing: Theme.space3

    PageHeader {
        Layout.fillWidth: true
        icon: "audio-lines"
        tint: "#ff5a5a"
        title: root.card.title || ""
        subtitle: root.card.subtitle || ""
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: root.card.value || ""
        color: "#ffffff"
        font.pixelSize: Theme.fontLarge
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideLeft
    }
    LevelBars {
        Layout.alignment: Qt.AlignHCenter
        level: root.card.level
        active: !!root.card.active
        bars: 34; barWidth: 3; maxHeight: 30
        color: "#ff5a5a"
        color2: Theme.brand
    }
    ActionBar {
        Layout.fillWidth: true
        actions: root.card.actions || []
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
}
