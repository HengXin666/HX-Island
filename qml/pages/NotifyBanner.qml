// NotifyBanner: one desktop notification dropping down from the island (notify/banner, notify_provider). 岛仔 grows
// the island itself into the notice (daozai src/app.rs:3122 notice_size 334 wide, extras.rs:826 draw_notice: title
// 11 semibold white at x 16, body 10.5 gray, the bell with its red dot at the right, a 关闭 capsule), so this is
// the content of the island's own shape, which hangs from the same 刘海 shoulders and grows downward to fit it.
// Unlike 岛仔's one-line notice it shows everything the notification says: app icon and name, the summary, the
// whole body (wrapped, links clickable), its picture and its actions, which go back to the app. It leaves after
// detail.timeoutMs (0: stays until answered, critical ones); the pointer on it pauses the count. A click on it
// opens it to the whole body (scrolls past kFULL_MAX_H) and the wider page width.
//   NotifyBanner { card: bannerCard; onAct: id => hub.activate(card.id, id) }
pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root
    objectName: "notifyBanner"
    property var card: null
    property bool running: true         // false: shots (a still frame, no countdown)
    property bool full: false           // opened by a click: the whole body, scrolling
    signal act(string actionId)

    readonly property int kNOTICE_W: 334 // daozai src/app.rs:3124 notice_size (external notice)
    readonly property int kPAD: 16       // daozai src/extras.rs:862 text x
    readonly property real kTITLE_PX: 11 // daozai src/extras.rs:862
    readonly property real kBODY_PX: 10.5 // daozai src/extras.rs:863
    readonly property int kBTN_H: 22     // daozai src/extras.rs:864 notice_button 20 high + its 1 px ring
    readonly property int kTOP: 9        // below the 刘海's top edge, as the 44 px notice centres its first line at 14
    readonly property int kBODY_LINES: 4
    readonly property int kFULL_MAX_H: 260
    readonly property int kIMG: 44

    readonly property var detail: card && card.detail ? card.detail : ({})
    readonly property bool critical: !!detail.critical
    readonly property string image: detail.image || ""
    readonly property int timeoutMs: detail.timeoutMs || 0
    readonly property var actions: {
        const a = []
        if (detail.hasDefault)
            a.push({ id: "default", label: "打开" })
        for (const x of (card && card.actions ? card.actions : []))
            a.push({ id: x.id, label: x.label })
        return a
    }

    implicitWidth: full ? Dz.kPW : kNOTICE_W
    implicitHeight: Math.ceil(col.y + col.height + 12)

    // ---- the countdown, paused while the pointer is on the banner or it is open ----
    property real leftMs: timeoutMs
    property int shownId: -1
    readonly property bool paused: hover.hovered || full || !running
    onCardChanged: {
        const id = detail.id !== undefined ? detail.id : -1
        if (id !== shownId) { // a new notification; an update in place keeps its place in the count
            shownId = id
            full = false
            body.contentY = 0
        }
        leftMs = timeoutMs
    }
    Timer {
        interval: 100
        repeat: true
        running: root.running && root.timeoutMs > 0 && !root.paused && root.visible
        onTriggered: {
            root.leftMs -= interval
            if (root.leftMs <= 0) {
                stop()
                root.act("expire:" + root.shownId)
            }
        }
    }
    HoverHandler { id: hover }
    MouseArea { // a click anywhere else opens it (under the text, so links and buttons keep their own clicks)
        anchors.fill: parent
        onClicked: root.full = !root.full
    }

    Column {
        id: col
        x: root.kPAD
        y: root.kTOP
        width: root.width - 2 * root.kPAD
        spacing: 4

        Item { // the app, the time, the bell with its red dot (daozai extras.rs:860)
            width: parent.width
            height: 16
            CardIcon { id: appIcon; icon: root.card ? (root.card.icon || "") + "|bell" : "bell"; size: 14; radius: 3; anchors.verticalCenter: parent.verticalCenter }
            Text {
                anchors.left: appIcon.right; anchors.leftMargin: 6
                anchors.right: tail.left; anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: root.card ? (root.card.title || "通知") : ""
                color: root.critical ? Dz.kRED : Dz.kGRAY
                font.family: Dz.kFONT
                font.pixelSize: root.kBODY_PX
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            Row {
                id: tail
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6
                Text {
                    visible: root.critical
                    text: "紧急"
                    color: Dz.kRED
                    font.family: Dz.kFONT
                    font.pixelSize: root.kBODY_PX
                    font.weight: Font.DemiBold
                }
                Text {
                    visible: (root.detail.queued || 0) > 0
                    text: "+" + (root.detail.queued || 0)
                    color: Dz.kDIM
                    font.family: Dz.kFONT
                    font.pixelSize: root.kBODY_PX
                }
                Item { // the bell and its red dot (daozai extras.rs:860-861: bell at 310, dot 2 px at +4,-4.5)
                    width: 14; height: 14
                    CardIcon { anchors.centerIn: parent; icon: "bell"; size: 12; tint: Dz.kGRAY; glyphScale: 1 }
                    Rectangle { x: 10; y: 0; width: 4; height: 4; radius: 2; color: Qt.rgba(1, 72 / 255, 72 / 255, 1) }
                }
            }
        }

        Row {
            width: parent.width
            spacing: 10
            Column {
                width: parent.width - (thumb.visible ? thumb.width + parent.spacing : 0)
                spacing: 3
                Text { // the summary (daozai extras.rs:862: 11 semibold white)
                    width: parent.width
                    visible: text !== ""
                    text: root.card ? (root.card.subtitle || "") : ""
                    color: "#ffffff"
                    font.family: Dz.kFONT
                    font.pixelSize: root.kTITLE_PX
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                    maximumLineCount: root.full ? 6 : 2
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                Flickable { // the whole body: up to four lines on the banner, all of it (scrolling) once opened
                    id: body
                    width: parent.width
                    visible: bodyText.text !== ""
                    height: root.full ? Math.min(bodyText.implicitHeight, root.kFULL_MAX_H) : Math.min(bodyText.implicitHeight, clampText.implicitHeight)
                    contentHeight: bodyText.implicitHeight
                    clip: true
                    interactive: root.full && contentHeight > height
                    boundsBehavior: Flickable.StopAtBounds
                    Text {
                        id: bodyText
                        width: body.width
                        text: root.detail.rich || (root.card ? (root.card.value || "") : "")
                        textFormat: Text.StyledText // safeRichText: escaped text, b i u br and http(s)/mailto links only
                        color: Dz.kGRAY
                        linkColor: Dz.kLINK
                        font.family: Dz.kFONT
                        font.pixelSize: root.kBODY_PX
                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                        lineHeight: 1.15
                        onLinkActivated: link => Qt.openUrlExternally(link)
                        HoverHandler { enabled: bodyText.hoveredLink !== ""; cursorShape: Qt.PointingHandCursor }
                    }
                    Text { // the same text cut at kBODY_LINES, only to measure the closed banner's height
                        id: clampText
                        visible: false
                        width: body.width
                        text: bodyText.text
                        textFormat: Text.StyledText
                        font: bodyText.font
                        lineHeight: 1.15
                        wrapMode: bodyText.wrapMode
                        maximumLineCount: root.kBODY_LINES
                    }
                }
                Text { // more than the closed banner shows
                    visible: !root.full && bodyText.implicitHeight > body.height + 1
                    text: "点击展开全文"
                    color: Dz.kDIM
                    font.family: Dz.kFONT
                    font.pixelSize: 10
                }
            }
            Rectangle { // the picture the notification carries (image-data / image-path), beside the text
                id: thumb
                visible: root.image !== "" && !root.full && pic.status !== Image.Error
                width: root.kIMG; height: root.kIMG
                radius: 8
                color: Dz.kCARD
                clip: true
                Image { id: pic; anchors.fill: parent; source: root.image; fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize: Qt.size(128, 128) }
            }
        }
        Rectangle { // opened: the picture at full width
            visible: root.full && root.image !== "" && bigPic.status !== Image.Error
            width: parent.width
            height: visible ? Math.min(160, bigPic.implicitHeight > 0 ? width * bigPic.implicitHeight / Math.max(1, bigPic.implicitWidth) : 120) : 0
            radius: 10
            color: Dz.kCARD
            clip: true
            Image { id: bigPic; anchors.fill: parent; source: root.full ? root.image : ""; fillMode: Image.PreserveAspectFit; asynchronous: true }
        }

        Flow { // the notification's own actions, then 关闭 (daozai extras.rs:864 notice_button: 20 high capsule)
            width: parent.width
            spacing: 6
            topPadding: 2
            Repeater {
                model: root.actions
                delegate: NoticeButton {
                    required property var modelData
                    label: modelData.label
                    primary: modelData.id === "default"
                    onClicked: root.act(modelData.id)
                }
            }
            NoticeButton { label: "关闭"; onClicked: root.act("dismiss") }
        }
    }

    Rectangle { // the time left, a hairline at the bottom that shortens (paused: it stops)
        visible: root.timeoutMs > 0
        x: root.kPAD
        y: root.height - 4
        height: 1.5
        radius: 0.75
        width: Math.max(0, (root.width - 2 * root.kPAD) * root.leftMs / Math.max(1, root.timeoutMs))
        color: Dz.kTRACK
    }

    component NoticeButton: Rectangle {
        id: btn
        property string label: ""
        property bool primary: false
        signal clicked()
        width: Math.min(150, Math.max(52, lbl.implicitWidth + 20))
        height: 22 // kBTN_H (an inline component cannot see root)
        radius: height / 2
        color: primary ? (tap.containsMouse ? Qt.lighter(Dz.kLINK, 1.15) : Dz.kLINK)
                       : (tap.containsMouse ? Dz.kBTN_HOVER : Dz.kBTN)
        Text {
            id: lbl
            anchors.centerIn: parent
            width: Math.min(implicitWidth, 130)
            text: btn.label
            color: "#ffffff"
            font.family: Dz.kFONT
            font.pixelSize: 11 // kBODY_PX 10.5, rounded (pixelSize is an int)
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            maximumLineCount: 1
        }
        MouseArea {
            id: tap
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: btn.clicked()
        }
    }
}
