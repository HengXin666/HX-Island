// HealthPage: 岛仔's 健康提醒 page 1:1 (daozai src/pages.rs:524-829, ref/water.png; BASELINE §2.3), water tab.
// Left: cups as litres in HERO bold + "/ 2.0 L", "今天 · 0% · 下次 10:25", a 151-wide BLUE bar, the remind toggle,
// 喝一口 (BLUE_DEEP) / 设置 capsules and 撤销. Divider at x 208. Right: the ring gauge (292,78) r 33 stroke 6 with the
// percent in it. Data: agenda card detail.water {enabled,count,goal,next}; actions water-drink / water-undo.
// The 喝水提醒/久坐提醒 segmented tabs go to the top bar via headerActions (久坐 has no data here: empty state).
//   HealthPage { card: agendaCard; hub: Hub }   (page width 419, height 140)
import QtQuick
import HxUi

Item {
    id: root
    objectName: "healthPage"
    property var card
    property QtObject hub
    property string tab: "water"
    readonly property string pageTitle: "健康"
    readonly property string pageTitleAccent: "提醒"
    readonly property color pageTitleAccentColor: tab === "water" ? bLUE : sIT_GREEN
    readonly property var headerActions: [{ id: "tab-water", label: "喝水提醒", segmented: true, selected: tab === "water" },
                                          { id: "tab-sit", label: "久坐提醒", segmented: true, selected: tab === "sit" }]
    function headerTriggered(id) { tab = id === "tab-sit" ? "sit" : "water" }

    readonly property color bLUE: Qt.rgb(82/255, 162/255, 255/255)       // daozai src/theme.rs BLUE
    readonly property color bLUE_DEEP: Qt.rgb(10/255, 96/255, 214/255)   // daozai src/calendar_ui.rs:20
    readonly property color sIT_GREEN: Qt.rgb(118/255, 196/255, 151/255) // daozai src/theme.rs SOFT_GREEN
    readonly property color gRAY: Qt.rgb(178/255, 178/255, 186/255)      // daozai src/theme.rs:27
    readonly property color bTN: Qt.rgb(40/255, 40/255, 43/255)          // daozai src/theme.rs:29
    readonly property color tRACK: Qt.rgb(34/255, 34/255, 37/255)        // daozai src/pages.rs bar track
    readonly property real hERO: 29                                      // daozai src/theme.rs:66
    readonly property real u: width / 419
    function P(v) { return v * u }

    readonly property var water: ((card && card.detail) || ({})).water || ({})
    readonly property real cupL: 0.25
    readonly property real litres: (water.count || 0) * cupL
    readonly property real goalL: (water.goal || 8) * cupL
    readonly property real frac: goalL > 0 ? Math.min(1, litres / goalL) : 0

    implicitWidth: 419
    implicitHeight: 140 * u
    function act(id) { if (root.hub && id) root.hub.activate(root.card.id, id) }

    Item {
        anchors.fill: parent
        visible: root.tab === "water"
        Row {
            x: root.P(44); y: root.P(61) - root.P(root.hERO)
            spacing: root.P(4)
            Text { id: big; text: root.litres.toFixed(1); color: "#ffffff"; font.pixelSize: root.P(root.hERO); font.weight: Font.Bold; font.features: { "tnum": 1 } }
            Text { anchors.baseline: big.baseline; text: "/ " + root.goalL.toFixed(1) + " L"; color: root.gRAY; font.pixelSize: root.P(11); font.weight: Font.DemiBold }
        }
        Rectangle { // remind toggle (162,36) 34x20 knob r8
            x: root.P(162); y: root.P(36); width: root.P(34); height: root.P(20); radius: height / 2
            color: root.water.enabled ? root.bLUE : root.tRACK
            Rectangle { width: root.P(16); height: width; radius: width / 2; color: "#ffffff"
                y: root.P(2); x: root.water.enabled ? parent.width - width - root.P(2) : root.P(2) }
        }
        Text { x: root.P(44); y: root.P(77) - root.P(11)
            text: "今天 · " + Math.round(root.frac * 100) + "%" + (root.water.next ? " · 下次 " + root.water.next : "")
            color: root.gRAY; font.pixelSize: root.P(11) }
        Rectangle { x: root.P(44); y: root.P(84); width: root.P(151); height: root.P(3.5); radius: root.P(1.75); color: root.tRACK
            Rectangle { width: parent.width * root.frac; height: parent.height; radius: parent.radius; color: root.bLUE } }
        Rectangle { // 喝一口
            x: root.P(43); y: root.P(98); width: root.P(62); height: root.P(25); radius: height / 2; color: root.bLUE_DEEP
            Text { anchors.centerIn: parent; text: "喝一口"; color: "#ffffff"; font.pixelSize: root.P(11.5); font.weight: Font.DemiBold }
            TapHandler { onTapped: root.act("water-drink") }
        }
        Rectangle { // 设置
            x: root.P(111); y: root.P(98); width: root.P(66); height: root.P(25); radius: height / 2; color: root.bTN
            Text { anchors.centerIn: parent; text: "设置"; color: "#ffffff"; font.pixelSize: root.P(11.5); font.weight: Font.DemiBold }
        }
        Text { x: root.P(191) - width / 2; y: root.P(114) - height + root.P(3); text: "撤销"; color: root.gRAY; font.pixelSize: root.P(10.5)
            TapHandler { onTapped: root.act("water-undo") } }
        Canvas { // ring gauge (292,78) r 33 stroke 6
            id: gauge
            x: root.P(292 - 37); y: root.P(78 - 37); width: root.P(74); height: width
            readonly property real f: root.frac
            onFChanged: requestPaint(); onWidthChanged: requestPaint()
            onPaint: {
                const g = getContext("2d"); g.reset()
                const c = width / 2, r = root.P(33)
                g.lineWidth = root.P(6); g.strokeStyle = Qt.rgb(28/255, 40/255, 58/255)
                g.beginPath(); g.arc(c, c, r, 0, Math.PI * 2); g.stroke()
                if (f > 0) { g.strokeStyle = root.bLUE; g.lineCap = "round"
                    g.beginPath(); g.arc(c, c, r, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * f); g.stroke() }
            }
        }
        Row {
            x: root.P(292) - width / 2; y: root.P(78) - height / 2
            Text { id: pct; text: Math.round(root.frac * 100); color: "#ffffff"; font.pixelSize: root.P(20); font.weight: Font.Bold; font.features: { "tnum": 1 } }
            Text { anchors.baseline: pct.baseline; text: "%"; color: root.gRAY; font.pixelSize: root.P(10) }
        }
    }
    Rectangle { x: root.P(208); y: root.P(36); width: 1; height: root.P(86); color: Qt.rgb(30/255, 30/255, 33/255) }
    Column { // 久坐: no data source on Linux yet -> 岛仔's empty state
        visible: root.tab === "sit"
        x: root.P(209.5) - width / 2; y: root.P(60)
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "久坐提醒未开启"; color: "#ffffff"; font.pixelSize: root.P(12.5); font.weight: Font.DemiBold }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "在设置里打开后，每坐满一段时间提醒你起来走走"; color: root.gRAY; font.pixelSize: root.P(10.5) }
    }
}
