// ShotStage: screenshot script for --screenshot-all. A desktop strip (wallpaper + a 50 px Plasma-like panel with a
// clock and tray glyphs) with the island in the panel strip (placement=panel: the surface's top is the screen's top,
// the pill is settings.pillTop down), in every state. Dark desktop for most shots, a light one
// for the contrast check. The C++ Shooter drives shotList / prepareShot / finishShot.
import QtQuick
import HxUi

Rectangle {
    id: stage
    required property QtObject hub
    required property QtObject pager
    property QtObject tray: null
    property QtObject audio: null   // a still frame of a song (AudioLevels.showStill), so the light is in the shots
    property QtObject palette: null
    property QtObject messengers: null // the provider; with --fixtures it serves tests/fixtures/messengers.json (fake)
    property var settings: ({})
    property int panel: 50
    property int gap: 6
    property bool lightDesk: false
    width: 960
    height: 200
    gradient: Gradient {
        orientation: Gradient.Horizontal
        GradientStop { position: 0; color: stage.lightDesk ? "#dfe7f1" : "#1b2130" }
        GradientStop { position: 0.55; color: stage.lightDesk ? "#eef0f6" : "#2a2740" }
        GradientStop { position: 1; color: stage.lightDesk ? "#f4e9ef" : "#3a2b3f" }
    }
    // soft wallpaper shapes, so the shadow and edges are judged on something that is not flat
    Rectangle { x: 90; y: 120; width: 300; height: 300; radius: 150; color: stage.lightDesk ? "#d3def0" : "#283453"; opacity: 0.8 }
    Rectangle { x: 640; y: 60; width: 380; height: 380; radius: 190; color: stage.lightDesk ? "#f1d9e6" : "#4a2f4f"; opacity: 0.55 }

    Rectangle { // the top panel the island sits under (stand-in for Plasma's)
        width: parent.width
        height: stage.panel
        color: stage.lightDesk ? Qt.rgba(0.96, 0.96, 0.97, 0.92) : Qt.rgba(0.09, 0.1, 0.12, 0.92)
        readonly property color ink: stage.lightDesk ? "#232629" : "#fcfcfc"
        Row {
            anchors.verticalCenter: parent.verticalCenter
            x: 16
            spacing: 18
            Icon { name: "layout-dashboard"; size: 20; color: parent.parent.ink }
            Icon { name: "folder"; size: 20; color: parent.parent.ink; opacity: 0.8 }
            Icon { name: "terminal"; size: 20; color: parent.parent.ink; opacity: 0.8 }
        }
        Row {
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: 18
            spacing: 14
            Icon { name: "volume-2"; size: 16; color: parent.parent.ink; anchors.verticalCenter: parent.verticalCenter }
            Icon { name: "wifi"; size: 16; color: parent.parent.ink; anchors.verticalCenter: parent.verticalCenter }
            Text { text: "00:32"; color: parent.parent.ink; font.pixelSize: Theme.fontBody; anchors.verticalCenter: parent.verticalCenter }
        }
    }

    QtObject {
        id: shotController
        property var card: ({})
        property bool leaving: false
        function act(id) {}
    }
    IslandSurface {
        id: island
        messengers: stage.messengers
        anchors.horizontalCenter: parent.horizontalCenter
        y: stage.settings.inPanel === false ? stage.panel + stage.gap - pad : 0
        hub: stage.hub
        pager: stage.pager
        tray: stage.tray
        audio: stage.audio
        palette: stage.palette
        controller: shotController
        settings: stage.settings
    }

    readonly property var shots: [
        { scene: "idle", state: "idle", h: 130, name: "idle" },
        { scene: "idle", state: "idle", h: 130, name: "idle-pinned", pinned: true },
        { scene: "media", state: "compact", h: 130, name: "compact-media" },
        { scene: "voice", state: "compact", h: 130, name: "compact-voice" },
        { scene: "video", state: "compact", h: 130, name: "compact-video" },
        { scene: "split", state: "compact", h: 130, name: "split" },
        { scene: "backup", state: "compact", h: 130, name: "compact-backup" },
        { scene: "media", state: "expanded", h: 330, name: "expanded-media" },
        { scene: "media-long", state: "compact", h: 130, name: "compact-media-long" },
        { scene: "media-long", state: "expanded", h: 330, name: "expanded-media-long" },
        { scene: "media", state: "expanded", page: "pxy/proxy", h: 330, name: "expanded-proxy" },
        { scene: "backup", state: "expanded", h: 300, name: "expanded-backup" },
        { scene: "voice", state: "expanded", h: 330, name: "expanded-voice" },
        { scene: "video", state: "expanded", h: 330, name: "expanded-video" },
        { scene: "tabs", state: "expanded", page: "dbus:hx-tokei/today", h: 300, name: "tabs-tokei" },
        { scene: "tabs", state: "expanded", page: "net/total", h: 300, name: "tabs-net" },
        { scene: "approval", state: "focus", h: 330, name: "approval" },
        { scene: "approval-high", state: "focus", h: 330, name: "approval-high", interrupt: true },
        { scene: "approval-password", state: "focus", h: 360, name: "approval-password" },
        { scene: "approval-high", state: "focus", h: 440, name: "approval-chain", interrupt: true, chain: true },
        { scene: "trusted", state: "compact", h: 130, name: "compact-trusted" },
        { scene: "reminder", state: "focus", h: 330, name: "reminder", interrupt: true },
        { scene: "media", state: "expanded", page: "tray", h: 300, name: "tray" },
        { scene: "media", state: "expanded", page: "tray", h: 520, name: "tray-menu", menu: "t2" },
        { scene: "media", state: "expanded", page: "tray", h: 520, name: "tray-submenu", menu: "t2", sub: true },
        { scene: "media", state: "compact", h: 130, name: "light-compact-media", light: true },
        { scene: "media", state: "expanded", h: 330, name: "light-expanded-media", light: true },
        { scene: "approval", state: "focus", h: 330, name: "light-approval", light: true },
        { scene: "approval-high", state: "focus", h: 440, name: "light-approval-chain", interrupt: true, chain: true, light: true },
        { scene: "media", state: "expanded", page: "tray", h: 520, name: "light-tray-menu", menu: "t2", light: true },
        { scene: "focus", state: "compact", h: 130, name: "compact-focus" },
        { scene: "agenda", state: "expanded", page: "agenda/today", h: 520, name: "expanded-agenda" },
        { scene: "focus", state: "expanded", page: "agenda/focus", h: 300, name: "expanded-focus" },
        { scene: "meeting", state: "focus", h: 330, name: "meeting", interrupt: true },
        { scene: "agenda", state: "expanded", page: "agenda/today", h: 520, name: "light-expanded-agenda", light: true },
        { scene: "weather", state: "expanded", page: "weather/now", h: 380, name: "expanded-weather" },
        { scene: "weather-stale", state: "expanded", page: "weather/cached", h: 380, name: "expanded-weather-stale" },
        { scene: "rain", state: "compact", h: 130, name: "compact-rain" },
        { scene: "rain", state: "expanded", page: "weather/rain", h: 330, name: "expanded-rain" },
        { scene: "weather", state: "hint", h: 130, name: "hint-weather" },
        { scene: "weather", state: "expanded", page: "weather/now", h: 380, name: "light-expanded-weather", light: true },
        { scene: "notify", state: "compact", h: 130, name: "compact-notify" },
        { scene: "notify", state: "expanded", page: "notify/inbox", h: 460, name: "expanded-notify" },
        { scene: "otp", state: "compact", h: 130, name: "compact-otp" },
        { scene: "otp", state: "expanded", page: "notify/otp", h: 330, name: "expanded-otp" },
        // overflow stress: 108 unread over 6 apps, long group / app names, long Chinese bodies, an 8-character code
        { scene: "notify-stress", state: "compact", h: 130, name: "compact-notify-stress" },
        { scene: "notify-stress", state: "expanded", page: "notify/stress", h: 520, name: "expanded-notify-stress" },
        { scene: "notify-body", state: "expanded", page: "notify/stress-body", h: 560, name: "expanded-notify-body" },
        { scene: "otp-stress", state: "compact", h: 130, name: "compact-otp-stress" },
        { scene: "otp-stress", state: "expanded", page: "notify/otp-stress", h: 400, name: "expanded-otp-stress" },
        { scene: "notify-stress", state: "expanded", page: "notify/stress", h: 520, name: "light-expanded-notify-stress", light: true },
        // a desktop notification dropping down from the island (notify/banner): short, long (four lines, then opened
        // by a click to the whole body), with a picture, with the app's actions, critical
        { scene: "banner-short", state: "banner", h: 160, name: "banner-short" },
        { scene: "banner-long", state: "banner", h: 200, name: "banner-long" },
        { scene: "banner-long", state: "banner", h: 340, name: "banner-long-open", bannerFull: true },
        { scene: "banner-image", state: "banner", h: 180, name: "banner-image" },
        { scene: "banner-image", state: "banner", h: 340, name: "banner-image-open", bannerFull: true },
        { scene: "banner-actions", state: "banner", h: 180, name: "banner-actions" },
        { scene: "banner-critical", state: "banner", h: 180, name: "banner-critical" },
        { scene: "banner-actions", state: "banner", h: 180, name: "light-banner-actions", light: true },
        { scene: "shelf", state: "expanded", page: "shelf/files", h: 360, name: "expanded-shelf" },
        { scene: "shelf", state: "expanded", page: "shelf/files", h: 400, name: "shelf-selected", select: 2 },
        { scene: "shelf", state: "expanded", page: "clip/history", h: 400, name: "expanded-clip" },
        { scene: "idle", state: "drop", h: 150, name: "drop-shelf" },
        // 消息 (WeChat / QQ): the unread logos on the resident bar, the account rail beside the open island (WeChat ①
        // ②, QQ), and two frames of the edge light (岛仔's product page: 收起时看红点，展开后选账号; 来消息了，岛边会亮起来)
        { scene: "idle", state: "idle", h: 130, name: "idle-messengers", msg: ["wechat:1", "wechat:2", "qq:1"] },
        { scene: "media", state: "expanded", h: 330, name: "expanded-messengers", msg: ["wechat:1", "wechat:2", "qq:1"] },
        { scene: "media", state: "expanded", h: 330, name: "expanded-messengers-fixture", msg: ["wechat:1", "wechat:2"] },
        { scene: "idle", state: "idle", h: 130, name: "message-light", msg: ["wechat:1"], msgLight: 0.45 },
        { scene: "idle", state: "idle", h: 130, name: "message-light-late", msg: ["wechat:1"], msgLight: 0.85 },
        { scene: "idle", state: "idle", h: 130, name: "message-light-qq", msg: ["qq:1"], msgLight: 0.45, msgApp: "qq" },
        { scene: "shelf-long", state: "expanded", page: "shelf/long", h: 320, name: "expanded-shelf-long" },
        { scene: "shelf-long", state: "expanded", page: "shelf/long", h: 320, name: "shelf-long-selected", select: 3 },
        { scene: "shelf-long", state: "expanded", page: "clip/long", h: 420, name: "expanded-clip-long" },
        { scene: "shelf-long", state: "expanded", page: "clip/long", h: 540, name: "clip-long-preview", clipOpen: "L1" },
        { scene: "quota-alone", state: "compact", h: 130, name: "compact-quota" },
        { scene: "quota", state: "expanded", page: "aiquota/all", h: 420, name: "expanded-quota" },
        { scene: "quota-none", state: "expanded", page: "aiquota/none", h: 300, name: "expanded-quota-local" },
        // overflow stress: a long place with extreme temperatures (hourly row), eight services, a long model, a big balance
        { scene: "weather-extreme", state: "expanded", page: "weather/extreme", h: 380, name: "expanded-weather-extreme" },
        { scene: "weather-hourly", state: "expanded", page: "weather/hourly", h: 380, name: "expanded-weather-hourly" },
        { scene: "weather-unset", state: "expanded", page: "weather/unset", h: 260, name: "expanded-weather-unset" },
        { scene: "quota-many", state: "compact", h: 130, name: "compact-quota-many" },
        { scene: "quota-many", state: "expanded", page: "aiquota/many", h: 400, name: "expanded-quota-many" },
        { scene: "quota-model", state: "expanded", page: "aiquota/model", h: 360, name: "expanded-quota-model" },
        { scene: "quota-local", state: "expanded", page: "aiquota/local", h: 360, name: "expanded-quota-local-sources" },
        { scene: "quota-local", state: "compact", h: 130, name: "compact-quota-local-sources" },
        { scene: "quota-balance", state: "expanded", page: "aiquota/balance", h: 360, name: "expanded-quota-balance" },
        // system notices over the pill (osd provider): each a moment, then the pill is back to what it showed
        { scene: "osd-volume", state: "compact", h: 130, name: "osd-volume" },
        { scene: "osd-mute", state: "compact", h: 130, name: "osd-mute" },
        { scene: "osd-brightness", state: "compact", h: 130, name: "osd-brightness" },
        { scene: "osd-caps", state: "compact", h: 130, name: "osd-caps" },
        { scene: "osd-im", state: "compact", h: 130, name: "osd-im" },
        { scene: "osd-power", state: "compact", h: 130, name: "osd-power" },
        { scene: "osd-battery", state: "compact", h: 130, name: "osd-battery" },
        { scene: "osd-bt", state: "compact", h: 130, name: "osd-bt" },
        { scene: "osd-volume", state: "compact", h: 130, name: "light-osd-volume", light: true },
        { scene: "media", state: "expanded", page: "tray", h: 420, name: "tray-hover", hover: "t16" },
        { scene: "media", state: "expanded", page: "tray", h: 420, name: "tray-hover-initial", hover: "t15" },
        // the frame under stress (r-frame): long words in the pill, more glyphs than fit, a page taller than the frame
        { scene: "frame-long-media", state: "compact", h: 130, name: "frame-pill-long-media" },
        { scene: "frame-long-job", state: "compact", h: 130, name: "frame-pill-long-job" },
        { scene: "frame-many", state: "expanded", page: "notify/inbox", h: 420, name: "frame-many-tall" },
        { scene: "frame-many", state: "expanded", page: "webx/frame-stat-long", h: 420, name: "frame-many-long" },
        { scene: "frame-long-media", state: "expanded", page: "mpris/frame_long", h: 420, name: "frame-media-long" },
        // system notices and status pages under long names and edge values (restyle lane r-osd)
        { scene: "osd-im-long", state: "compact", h: 130, name: "osd-im-long" },
        { scene: "osd-im-en", state: "compact", h: 130, name: "osd-im-en" },
        { scene: "osd-bt-long", state: "compact", h: 130, name: "osd-bt-long" },
        { scene: "osd-bt-off", state: "compact", h: 130, name: "osd-bt-off" },
        { scene: "osd-bt-low", state: "compact", h: 130, name: "osd-bt-low" },
        { scene: "osd-volume-max", state: "compact", h: 130, name: "osd-volume-max" },
        { scene: "osd-brightness-zero", state: "compact", h: 130, name: "osd-brightness-zero" },
        { scene: "osd-power-full", state: "compact", h: 130, name: "osd-power-full" },
        { scene: "osd-battery-zero", state: "compact", h: 130, name: "osd-battery-zero" },
        { scene: "osd-num-off", state: "compact", h: 130, name: "osd-num-off" },
        { scene: "tabs", state: "expanded", page: "top/top", h: 300, name: "tabs-top" },
        { scene: "hxapps", state: "expanded", page: "pxy/proxy", h: 400, name: "expanded-hxapps-6" }, // 640 wide, six apps
        { scene: "perf-full", state: "expanded", page: "top/full", h: 330, name: "expanded-perf-full" },
        { scene: "perf-full", state: "expanded", page: "net/busy", h: 300, name: "expanded-net-busy" },
        { scene: "perf-full", state: "expanded", page: "pxy/proxy-long", h: 330, name: "expanded-proxy-long" },
        { scene: "backup-long", state: "compact", h: 130, name: "compact-backup-long" },
        { scene: "backup-long", state: "expanded", page: "hako/capture-long", h: 300, name: "expanded-backup-long" },
        { scene: "approval-long", state: "focus", h: 520, name: "approval-long" },
        { scene: "voice-long", state: "expanded", h: 360, name: "expanded-voice-long" },
        // agenda overflow stress: long todos / meetings / places, many rows, a break, an empty day
        { scene: "agenda-long", state: "expanded", page: "agenda/today-long", h: 640, name: "expanded-agenda-long" },
        { scene: "agenda-empty", state: "expanded", page: "agenda/today-empty", h: 330, name: "expanded-agenda-empty" },
        { scene: "focus-break", state: "compact", h: 130, name: "compact-focus-break" },
        { scene: "focus-break", state: "expanded", page: "agenda/focus-break", h: 300, name: "expanded-focus-break" },
        { scene: "meeting-long", state: "focus", h: 360, name: "meeting-long", interrupt: true }
    ]

    // the settings parity shots (docs/settings-audit.md › 岛上对照): each settings row that changes what the island
    // shows, rendered with the default (a) and with that one value changed (b) through IslandSurface.overrides.
    // Rows whose effect is behaviour (timing, a process, a provider's data) are checked by tst_settings_audit instead
    readonly property var parity: [
        { row: "01", name: "clock-12h", scene: "idle", state: "idle", h: 130, set: { "general.clock_12h": true } },
        { row: "02", name: "period", scene: "idle", state: "idle", h: 130, set: { "general.period": "detail" } },
        { row: "03", name: "seconds", scene: "idle", state: "idle", h: 130, set: { "general.show_seconds": true } },
        { row: "04", name: "date", scene: "idle", state: "idle", h: 130, set: { "general.resident_date": "solar" } },
        { row: "09", name: "shape", scene: "idle", state: "idle", h: 130, set: { "appearance.shape": "capsule" } },
        { row: "11", name: "page-off", scene: "media", state: "expanded", h: 330, set: { "pages.enabled": { "music": false } } },
        { row: "12", name: "page-order", scene: "weather", state: "expanded", page: "weather/now", h: 380, set: { "pages.order": ["weather", "music"] } },
        { row: "14", name: "show-clock", scene: "idle", state: "idle", h: 130, set: { "general.show_clock": false } },
        { row: "15", name: "show-battery", scene: "idle-battery", state: "idle", h: 130, set: { "general.show_battery": false } },
        { row: "16", name: "show-weather", scene: "weather", state: "idle", h: 130, set: { "general.show_weather": false } },
        { row: "17", name: "show-quota", scene: "quota", state: "idle", h: 130, set: { "general.show_quota": false } },
        { row: "20", name: "resident-order", scene: "weather", state: "idle", h: 130, set: { "general.resident_order": ["weather", "clock", "battery"] } },
        { row: "24", name: "banner", scene: "banner-short", state: "banner", h: 160, set: { "notify.enabled": false } },
        { row: "65", name: "msg-rail", scene: "media", state: "expanded", h: 330, msg: ["wechat:1", "qq:1"], set: { "messenger.rail": false } },
        { row: "67", name: "opacity", scene: "media", state: "expanded", h: 330, light: true, set: { "appearance.opacity": 60 } },
        { row: "67", name: "opacity-idle", scene: "idle", state: "idle", h: 130, light: true, set: { "appearance.opacity": 60 } },
        { row: "69", name: "page-arrows", scene: "media", state: "expanded", h: 330, set: { "general.page_arrows": false } }
    ]
    function shotList() {
        const list = shots.map((s, i) => Object.assign({}, s, { theme: "dark",
            file: String(i + 1).padStart(2, "0") + "-" + s.name, wait: s.hover ? 900 : s.bannerFull ? 700 : s.menu || s.chain || s.select || s.clipOpen ? 500 : 350 }))
        for (const p of parity)
            for (const side of ["a", "b"])
                list.push(Object.assign({}, p, { theme: "dark", wait: 450, overrides: side === "b" ? p.set : ({}),
                                                 file: "P" + p.row + side + "-" + p.name }))
        return list
    }
    function prepareShot(shot) {
        Theme.mode = shot.theme
        island.overrides = shot.overrides || ({})
        lightDesk = !!shot.light
        if (hub.setScene)
            hub.setScene(shot.scene)
        pager.reset()
        if (tray)
            tray.setPinnedIds(shot.pinned ? ["TelegramDesktop", "fcitx", "steam"] : [])
        shotController.card = shot.interrupt ? hub.top : ({})
        island.forcedState = shot.state
        island.forcedPage = shot.page || ""
        island.hintTime = shot.state === "hint" ? "00:32" : ""
        if (shot.msg)
            setUnread(shot.msg)
        if (shot.msgLight !== undefined)
            Qt.callLater(() => {
                const light = findByName(island, "messageLight")
                if (light) { light.still = true; light.freezeAt(shot.msgApp || "wechat", shot.msgLight) }
            })
        height = shot.h
        if (shot.menu)
            Qt.callLater(() => openMenu(shot))
        if (shot.chain)
            Qt.callLater(openChain)
        if (shot.select)
            Qt.callLater(() => selectShelf(shot.select))
        if (shot.clipOpen)
            Qt.callLater(() => openClip(shot.clipOpen))
        if (shot.hover)
            Qt.callLater(() => hoverTray(shot.hover))
        Qt.callLater(() => { // after the scene's card reached it (a new notification closes it)
            const banner = findByName(island, "notifyBanner")
            if (banner)
                banner.full = !!shot.bannerFull
        })
    }
    // the 消息 shots' unread accounts ("wechat:1" = WeChat ①) on the fixture provider: simulateArrival / activate
    // (the forced still state never plays the light from arrived)
    function setUnread(keys) {
        const m = stage.messengers
        if (!m || !m.fake)
            return
        for (const i of m.instances) {
            const want = keys.indexOf(i.app + ":" + i.index) >= 0
            if (want && !i.unread)
                m.simulateArrival(i.id)
            else if (!want && i.unread)
                m.activate(i.id)
        }
    }
    // the tray icon under a pointer (its disc, the line under the grid, its tooltip after the delay)
    function hoverTray(key) {
        const page = findByName(island, "trayPage")
        if (page)
            page.shotHoverKey = key
    }
    // one clip row opened to its preview, as a tap on its chevron does
    function openClip(key) {
        const page = findByName(island, "clipPage")
        if (page)
            page.openKey = key
    }
    // the first n shelf rows selected, as taps on them would
    function selectShelf(n) {
        const page = findByName(island, "shelfPage")
        if (!page)
            return
        const picked = {}
        page.items.slice(0, n).forEach(i => picked[i.key] = true)
        page.selected = picked
    }
    // the requester's process chain, as a tap on it opens it
    function openChain() {
        const page = findByName(island, "approvalPage")
        if (page)
            page.chainOpen = true
    }
    function findByName(item, name) {
        if (!item)
            return null
        if (item.objectName === name)
            return item
        const kids = item.children || []
        for (let i = 0; i < kids.length; ++i) {
            const hit = findByName(kids[i], name)
            if (hit)
                return hit
        }
        return null
    }
    function openMenu(shot) {
        // right click on the second tray icon, where a pointer would be
        island.openTrayMenu(shot.menu, width / 2 - 90, panel + gap + 60)
        if (shot.sub)
            Qt.callLater(() => island.trayMenu.activate(3)) // the 状态 submenu of the fixture menu
    }
    function finishShot(shot) {
        island.overrides = ({})
        island.closeTrayMenu()
        const light = findByName(island, "messageLight")
        if (light) { light.still = false; light.stop() }
        const trayPage = findByName(island, "trayPage")
        if (trayPage)
            trayPage.shotHoverKey = ""
    }
}
