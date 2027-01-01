// OtpPage: a verification code from a notification, a transient activity (it pops over the island until copied,
// closed or hidden, and gets no page dot). 岛仔's code card (extras.rs MailCode: 270 x 60, the bell, the sender grey
// over the code 27 bold green, 复制 at the right; here at 520/419, its own small island): the app's icon at the left,
// 「微信 · 验证码 · 56 秒后隐藏」 grey over the code big, bold, green and mono (shrunk to fit its room), both centred
// between the icon and the capsules as 岛仔's, then 关闭 and 复制 as capsules
// (复制 in the accent). A tap on the code copies it too. The countdown runs from detail.hideSec and
// updatedAt, ticking only while this is on screen; the card hides itself after providers.notify.otp_hide_s.
//   OtpPage { card: activity; hub: Hub }
import QtQuick
import QtQuick.Layouts
import HxUi

Item {
    id: root
    property var card
    property QtObject hub
    readonly property bool isTransient: true // "transient" is a reserved word in QML: the frame reads isTransient
    readonly property var titleParts: ["验证", "码"]
    readonly property color accent: "#30d158" // 岛仔 theme::GREEN, the code's own colour
    readonly property int hideSec: card && card.detail && card.detail.hideSec ? card.detail.hideSec : 0
    property real now: Date.now()
    readonly property int secondsLeft: hideSec > 0 && card.updatedAt
                                ? Math.max(0, Math.ceil(hideSec - (now - card.updatedAt) / 1000)) : 0
    implicitWidth: 380
    implicitHeight: 74

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.secondsLeft > 0
        onTriggered: root.now = Date.now()
    }

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 18
        anchors.rightMargin: 16
        spacing: 12

        CardIcon {
            Layout.preferredWidth: 28
            Layout.preferredHeight: 28
            icon: (root.card && root.card.icon || "") + "|key"
            size: 28
            radius: 7
            tint: "#b2b2ba"
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 60
            spacing: 0
            Text {
                Layout.fillWidth: true
                text: [root.card && root.card.title || "", "验证码", root.secondsLeft > 0 ? root.secondsLeft + " 秒后隐藏" : ""]
                      .filter(s => s !== "").join(" · ")
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                color: "#8e8e93"
                font.pixelSize: Theme.fontSmall
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            Text {
                objectName: "otpCode"
                Layout.fillWidth: true
                Layout.preferredHeight: 38
                text: root.card ? root.card.value || "" : ""
                textFormat: Text.PlainText
                color: root.card && root.card.active ? Qt.rgba(1, 1, 1, 0.9) : "#30d158"
                font.family: Theme.fontMono
                font.pixelSize: 33
                font.weight: Font.Bold
                font.letterSpacing: 2
                font.features: { "tnum": 1 }
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: Theme.fontLarge
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.hub.activate(root.card.id, "copy") }
            }
        }
        TransientActions {
            Layout.preferredWidth: Math.min(implicitWidth, root.width * 0.45)
            Layout.preferredHeight: implicitHeight
            actions: root.card ? root.card.actions || [] : [] // 已复制 once copied (notify_parse.cpp)
            accent: root.accent
            onTriggered: id => root.hub.activate(root.card.id, id)
        }
    }
}
