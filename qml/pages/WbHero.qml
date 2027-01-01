// WbHero: the workbench's left-column headline, as 岛仔's "0/3 已完成": a big bold number (or time) and beside it
// two short lines, the first in the section's accent when `hot`. The number shrinks to fit before anything is cut;
// the lines elide.
//   WbHero { value: "1/3"; caption: "已完成"; detail: "喝水 3/8"; accent: Theme.success }
import QtQuick
import HxUi

Item {
    id: root
    property string value: ""
    property string caption: ""
    property string detail: ""
    property bool hot: false      // the caption in the accent (进行中, 15 分钟后, 验证码)
    property color accent: Theme.brand
    property int valueSize: 44
    property color muted: "#8e8e93"
    readonly property real numberW: Math.min(number.implicitWidth, width * 0.62)
    implicitHeight: 48
    clip: true

    Text {
        id: number
        objectName: "wbHeroValue"
        anchors.verticalCenter: parent.verticalCenter
        width: root.numberW
        height: root.height
        text: root.value
        color: "#ffffff"
        font.pixelSize: root.valueSize
        font.weight: Font.Bold
        font.features: { "tnum": 1 }
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: 22
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    Column {
        x: root.numberW + 8
        width: Math.max(0, root.width - x)
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 6
        spacing: 1
        Text {
            objectName: "wbHeroTop"
            width: parent.width
            visible: text !== ""
            text: root.caption
            color: root.hot ? root.accent : root.muted
            font.pixelSize: 12
            font.weight: root.hot ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
            maximumLineCount: 1
        }
        Text {
            objectName: "wbHeroBottom"
            width: parent.width
            visible: text !== ""
            text: root.detail
            color: "#ffffff"
            font.pixelSize: 14
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            maximumLineCount: 1
        }
    }
}
