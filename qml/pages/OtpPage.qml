// OtpPage: a verification code from a notification, big enough to read off and one 复制 away. The app it came
// from, the code itself in the mono face, the notification's summary (the code masked there), then 关闭 and the
// white 复制 pill (已复制 once copied). The card hides itself after providers.notify.otp_hide_s.
//   OtpPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

import "island.js" as Island

ColumnLayout {
    id: root
    property var card
    property QtObject hub
    spacing: Theme.space2

    RowLayout {
        spacing: 8
        CardIcon { icon: (root.card.icon || "") + "|key"; size: 16; radius: 4 }
        Text {
            text: (root.card.title ? root.card.title + " · " : "") + "验证码"
            color: Qt.rgba(1, 1, 1, 0.5)
            font.pixelSize: Theme.fontSmall
        }
    }
    Text {
        objectName: "otpCode"
        Layout.fillWidth: true
        Layout.topMargin: 2
        text: root.card.value || ""
        color: "#ffffff"
        font.family: Theme.fontMono
        font.pixelSize: Theme.fontDisplay + 6
        font.weight: Font.DemiBold
        font.letterSpacing: 4
        font.features: { "tnum": 1 }
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: root.card.subtitle || ""
        color: Qt.rgba(1, 1, 1, 0.6)
        font.pixelSize: Theme.fontSmall
        elide: Text.ElideRight
    }
    ActionBar {
        Layout.fillWidth: true
        Layout.topMargin: Theme.space2
        actions: root.card.actions || []
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
}
