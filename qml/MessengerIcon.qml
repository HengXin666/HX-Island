// MessengerIcon: 岛仔's messenger logo centred on (cx, cy) at `k` (daozai src/messenger.rs): WeChat is wechat_icon()
// (its two bubbles, 24 px box about the centre), QQ is assets/qq-client.png drawn 19 px. A provider's own icon
// (instance.icon) is not used: the logo is the same for every account, the badge tells them apart.
//   MessengerIcon { app: "wechat"; cx: 20; cy: 18; k: 1 }
import QtQuick

Image {
    property string app: "wechat"
    property real cx: 0
    property real cy: 0
    property real k: 1
    readonly property real box: (app === "qq" ? 19 : 24) * k
    x: cx - box / 2
    y: cy - box / 2
    width: box
    height: box
    source: "assets/messengers/" + (app === "qq" ? "qq" : "wechat") + ".png"
    sourceSize: Qt.size(app === "qq" ? 64 : 96, app === "qq" ? 64 : 96)
    smooth: true
    mipmap: true
}
