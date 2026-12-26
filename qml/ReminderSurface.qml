// ReminderSurface: the urgency-3 reminder that drops out of the island, one per screen, all bound to the same
// ReminderController: acting on any screen plays the exit everywhere. Not a system notification: stays until
// acted on. Entrance = spring drop + scale + one glow pulse; exit = lift and fade; all Animators, all finite.
//   ReminderSurface { controller: reminderController }   (C++ reads inputRect)
import QtQuick
import QtQuick.Layouts
import HxUi

Item {
    id: root
    required property QtObject controller
    property int pad: 16 // = ScreenManager::kPad, the card's top sits where the pill's top is
    readonly property var card: controller ? controller.card : ({})
    readonly property bool leaving: controller ? controller.leaving : false
    readonly property var fallbackActions: [
        { id: "done", label: "喝了", style: "primary", icon: "check" },
        { id: "snooze", label: "10 分钟后", style: "plain", icon: "clock" },
        { id: "mute", label: "静音", style: "plain", icon: "bell" }
    ]
    readonly property var actions: card && card.actions && card.actions.length ? card.actions : fallbackActions
    readonly property rect inputRect: Qt.rect(face.x, root.pad, face.width, face.height)

    implicitWidth: 460
    implicitHeight: 330

    function enter() {
        if (Theme.reducedMotion) {
            face.opacity = 1; face.scale = 1; face.y = root.pad; glow.opacity = 0.35
            return
        }
        exitAnim.stop()
        enterAnim.restart()
    }
    Component.onCompleted: enter()
    onLeavingChanged: if (leaving) { enterAnim.stop(); exitAnim.restart() } else enter()

    ParallelAnimation {
        id: enterAnim
        YAnimator { target: face; from: root.pad - 34; to: root.pad; duration: Theme.durSlow; easing.type: Easing.OutBack; easing.overshoot: 1.6 }
        ScaleAnimator { target: face; from: 0.55; to: 1; duration: Theme.durSlow; easing.type: Easing.OutBack; easing.overshoot: 1.3 }
        OpacityAnimator { target: face; from: 0; to: 1; duration: Theme.durBase }
        SequentialAnimation {
            PauseAnimation { duration: Theme.durBase }
            OpacityAnimator { target: glow; from: 0; to: 1; duration: Theme.durBase }
            OpacityAnimator { target: glow; from: 1; to: 0.35; duration: Theme.durSlow * 2; easing.type: Easing.InOutQuad }
        }
    }
    ParallelAnimation {
        id: exitAnim
        YAnimator { target: face; to: root.pad - 24; duration: Theme.durBase; easing.type: Easing.InCubic }
        ScaleAnimator { target: face; to: 0.7; duration: Theme.durBase; easing.type: Easing.InCubic }
        OpacityAnimator { target: face; to: 0; duration: Theme.durBase }
    }

    Item {
        id: face
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.pad
        width: 400
        height: body.implicitHeight + 2 * Theme.space5
        transformOrigin: Item.Top
        opacity: 0

        BorderImage {
            anchors.fill: parent
            anchors.margins: -28
            source: "shadow.png"
            border { left: 40; top: 40; right: 40; bottom: 40 }
        }
        // glow: two soft brand rings, pulsed once on entrance
        Item {
            id: glow
            anchors.fill: parent
            opacity: 0
            Rectangle {
                anchors.fill: parent
                anchors.margins: -6
                radius: Theme.radius2xl + 6
                color: "transparent"
                border.width: 4
                border.color: Qt.rgba(Theme.brand.r, Theme.brand.g, Theme.brand.b, 0.16)
            }
            Rectangle {
                anchors.fill: parent
                anchors.margins: -2
                radius: Theme.radius2xl + 2
                color: "transparent"
                border.width: 2
                border.color: Qt.rgba(Theme.brand.r, Theme.brand.g, Theme.brand.b, 0.45)
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: Theme.radius2xl
            color: Theme.card
            border.width: 1
            border.color: Qt.rgba(Theme.brand.r, Theme.brand.g, Theme.brand.b, 0.5)
        }
        Icon {
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: Theme.space4
            name: "sparkles"
            size: 18
            color: Theme.brand
            opacity: 0.8
        }

        ColumnLayout {
            id: body
            anchors.fill: parent
            anchors.margins: Theme.space5
            spacing: Theme.space3

            RowLayout {
                spacing: Theme.space3
                Layout.fillWidth: true
                Rectangle {
                    implicitWidth: 44
                    implicitHeight: 44
                    radius: 22
                    color: Theme.brandSoft
                    CardIcon {
                        anchors.centerIn: parent
                        icon: root.card && root.card.icon ? root.card.icon : "bell"
                        title: root.card ? root.card.title || "" : ""
                        size: 26
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        Layout.fillWidth: true
                        Layout.rightMargin: Theme.space5
                        text: root.card ? root.card.title || "" : ""
                        // brand pink reads on dark; on white it needs more depth
                        color: Theme.dark ? Theme.brand : Qt.darker(Theme.brand, 1.45)
                        font.pixelSize: Theme.fontTitle
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        text: root.card ? root.card.value || "" : ""
                        color: Theme.mutedForeground
                        font.pixelSize: Theme.fontSmall
                    }
                }
            }
            Text {
                Layout.fillWidth: true
                visible: text.length > 0
                text: root.card ? root.card.subtitle || "" : ""
                color: Theme.foreground
                font.pixelSize: Theme.fontBody
                lineHeight: 1.25
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.space1
                spacing: Theme.space2
                Repeater {
                    model: root.actions
                    Button {
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        size: "md"
                        kind: modelData.style === "primary" ? "primary" : index === root.actions.length - 1 ? "ghost"
                            : Theme.dark ? "soft" : "secondary"
                        iconName: modelData.icon || ""
                        text: modelData.label || modelData.id
                        enabled: !root.leaving
                        onClicked: root.controller.act(modelData.id)
                    }
                }
            }
        }
    }
}
