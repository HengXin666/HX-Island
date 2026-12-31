// OtpPage: a verification code from a notification, as 岛仔's code card: the app it came from and, on the right, how
// long until it hides (detail.hideSec from updatedAt); the code big, green and mono, shrunk to fit the width; the
// notification's summary (the code masked there), two lines at most; then 关闭 and the white 复制 pill (已复制 once
// copied). A tap on the code copies it too. The card hides itself after providers.notify.otp_hide_s; the countdown
// ticks only while this page is on screen.
//   OtpPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

ColumnLayout {
    id: root
    property var card
    property QtObject hub
    readonly property int hideSec: card.detail && card.detail.hideSec ? card.detail.hideSec : 0
    property real now: Date.now()
    readonly property int secondsLeft: hideSec > 0 && card.updatedAt
                                ? Math.max(0, Math.ceil(hideSec - (now - card.updatedAt) / 1000)) : 0
    spacing: Theme.space2

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.secondsLeft > 0
        onTriggered: root.now = Date.now()
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.space2
        CardIcon { icon: (root.card.icon || "") + "|key"; size: 16; radius: 4 }
        Text {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: (root.card.title ? root.card.title + " · " : "") + "验证码"
            color: Qt.rgba(1, 1, 1, 0.6)
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
        Text {
            visible: root.secondsLeft > 0
            text: root.secondsLeft + " 秒后隐藏"
            color: Qt.rgba(1, 1, 1, 0.55)
            font.pixelSize: Theme.fontCaption
            font.features: { "tnum": 1 }
        }
    }
    Text {
        objectName: "otpCode"
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.fontDisplay + 12
        text: root.card.value || ""
        color: root.card.active ? Qt.rgba(1, 1, 1, 0.9) : Theme.success
        font.family: Theme.fontMono
        font.pixelSize: Theme.fontDisplay
        font.weight: Font.DemiBold
        font.letterSpacing: 3
        font.features: { "tnum": 1 }
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: Theme.fontLarge
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: root.hub.activate(root.card.id, "copy") }
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: root.card.subtitle || ""
        color: Qt.rgba(1, 1, 1, 0.6)
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap // CJK breaks anywhere, Latin words stay whole
        maximumLineCount: 2
        elide: Text.ElideRight
    }
    ActionBar {
        Layout.fillWidth: true
        Layout.topMargin: Theme.space1
        actions: root.card.actions || []
        onTriggered: id => root.hub.activate(root.card.id, id)
    }
}
