// MessengerIcon: 岛仔's messenger logo centred on (cx, cy) at `k` (daozai src/messenger.rs): WeChat is wechat_icon()
// (its two bubbles, 24 px box about the centre), QQ is assets/qq-client.png drawn 19 px: the logo is the same for
// every account, the badge tells them apart. Any other app (the rail lists every message source) is its theme icon
// (instance.icon, image://appicon/...) in a 22 px box.
//   MessengerIcon { app: "wechat"; cx: 20; cy: 18; k: 1 }   MessengerIcon { app: i.app; icon: i.icon; ... }
import QtQuick

Image {
    property string app: "wechat"
    property real cx: 0
    property real cy: 0
    property real k: 1
    property url icon
    readonly property bool bundled: app === "wechat" || app === "qq"
    readonly property real box: (app === "qq" ? 19 : bundled ? 24 : 22) * k
    x: cx - box / 2
    y: cy - box / 2
    width: box
    height: box
    source: bundled ? "assets/messengers/" + app + ".png" : icon
    sourceSize: Qt.size(app === "qq" ? 64 : 96, app === "qq" ? 64 : 96)
    smooth: true
    mipmap: true
}
