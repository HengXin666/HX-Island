// SetFeatureHeader: the card on top of every feature section: 36×36 page icon, name 15 + description 11.5 gray 175,
// at the right the 已开启 / 已关闭 chip and 打开 (on) or 开启 (off); off adds 「X」已关闭… in amber
// (daozai src/extras.rs:3269 settings_feature_header).
//   SetFeatureHeader { icon: "weather"; name: "天气"; description: "当地天气与七日预报"; on: true; onOpen: ...; onEnable: ... }
import QtQuick
import QtQuick.Layouts

SetCard {
    id: head
    property string icon
    property string name
    property string description
    property bool on: true
    signal open()
    signal enable()
    Item {
        Layout.fillWidth: true
        implicitHeight: 40
        Image {
            y: 2; width: 36; height: 36
            source: "assets/settings-icons/" + head.icon + ".png"
            sourceSize: Qt.size(72, 72)
            smooth: true; mipmap: true
        }
        Column {
            x: 36 + 4 + 8
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - x - actions.width - 8
            spacing: 2
            SetText { width: parent.width; px: 15; text: head.name }
            SetText { width: parent.width; px: 11.5; text: head.description; color: SetPal.featureDesc; wrapMode: Text.Wrap; maximumLineCount: 2 }
        }
        Row {
            id: actions
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8
            SetChip { on: head.on; anchors.verticalCenter: parent.verticalCenter }
            SetButton { text: head.on ? "打开" : "开启"; anchors.verticalCenter: parent.verticalCenter; onClicked: head.on ? head.open() : head.enable() }
        }
    }
    SetText {
        visible: !head.on
        Layout.fillWidth: true
        px: 12
        text: "「" + head.name + "」已关闭，不会在后台同步或提醒"
        color: SetPal.warn
        wrapMode: Text.Wrap
    }
}
