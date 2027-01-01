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
        { scene: "shelf", state: "expanded", page: "shelf/files", h: 360, name: "expanded-shelf" },
        { scene: "shelf", state: "expanded", page: "shelf/files", h: 400, name: "shelf-selected", select: 2 },
        { scene: "shelf", state: "expanded", page: "clip/history", h: 400, name: "expanded-clip" },
        { scene: "idle", state: "drop", h: 150, name: "drop-shelf" },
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
        { scene: "quota-many", state: "compact", h: 130, name: "compact-quota-many" },
        { scene: "quota-many", state: "expanded", page: "aiquota/many", h: 400, name: "expanded-quota-many" },
        { scene: "quota-model", state: "expanded", page: "aiquota/model", h: 360, name: "expanded-quota-model" },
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
        { scene: "meeting-long", state: "focus", h: 360, name: "meeting-long", interrupt: true },
        // the 岛仔 frame (HX-Island#80 a0): the notch, its top bar, arrows and dots, side by side with ref/*.png
        { scene: "frame-all", state: "expanded", page: "mpris/hxloli_studio", h: 240, name: "frame-music" },
        { scene: "frame-all", state: "expanded", page: "agenda/focus", h: 240, name: "frame-focus" },
        { scene: "frame-all", state: "expanded", page: "agenda/today", h: 240, name: "frame-work" },
        { scene: "idle", state: "expanded", page: "page:weather", h: 240, name: "frame-empty" },
        { scene: "frame-all", state: "expanded", page: "tray", h: 240, name: "frame-tray" },
        { scene: "frame-resident", state: "hint", h: 90, name: "frame-compact" },
        { scene: "media", state: "compact", h: 90, name: "frame-compact-media" },
        { scene: "frame-all", state: "expanded", page: "weather/now", h: 240, name: "frame-pages-4", pages: ["music", "focus", "weather", "tray"] },
        { scene: "otp", state: "expanded", page: "notify/otp", h: 260, name: "frame-transient-otp" },
        // the workbench (日程 / 待办 / 消息 / 置物架 / 剪贴板 on one page, HX-Island#84), each section, then long words and big numbers
        { scene: "workbench", state: "expanded", page: "agenda/wb", section: "agenda", h: 240, name: "workbench-agenda" },
        { scene: "workbench", state: "expanded", page: "agenda/wb", section: "todo", h: 240, name: "workbench-todo" },
        { scene: "workbench", state: "expanded", page: "agenda/wb", section: "inbox", h: 240, name: "workbench-inbox" },
        { scene: "workbench", state: "expanded", page: "agenda/wb", section: "shelf", h: 240, name: "workbench-shelf" },
        { scene: "workbench", state: "expanded", page: "agenda/wb", section: "clip", h: 240, name: "workbench-clip" },
        { scene: "workbench", state: "expanded", page: "agenda/wb", section: "shelf", h: 240, name: "workbench-shelf-picked", select: 2 },
        { scene: "workbench-long", state: "expanded", page: "agenda/wb-long", section: "agenda", h: 240, name: "workbench-long-agenda" },
        { scene: "workbench-long", state: "expanded", page: "agenda/wb-long", section: "todo", h: 240, name: "workbench-long-todo" },
        { scene: "workbench-long", state: "expanded", page: "agenda/wb-long", section: "inbox", h: 240, name: "workbench-long-inbox" },
        { scene: "workbench-long", state: "expanded", page: "agenda/wb-long", section: "shelf", h: 240, name: "workbench-long-shelf" },
        { scene: "workbench-long", state: "expanded", page: "agenda/wb-long", section: "clip", h: 240, name: "workbench-long-clip" },
        { scene: "workbench-empty", state: "expanded", page: "agenda/today-empty", section: "agenda", h: 240, name: "workbench-empty" },
        // music page with its lyric column, and long names (lane p1, #80 / #86)
        { scene: "media-lyrics", state: "expanded", h: 240, name: "frame-music-lyrics" },
        { scene: "media-long", state: "expanded", h: 240, name: "frame-music-long" },
        // transient activities in the frame (lane p5): every line one line, elided, the island never grows
        { scene: "reminder-long", state: "focus", h: 260, name: "reminder-long", interrupt: true },
        { scene: "voice", state: "expanded", page: "voice/record", h: 260, name: "frame-transient-voice" },
        { scene: "voice-long", state: "expanded", page: "voice/long", h: 260, name: "frame-transient-voice-long" },
        { scene: "otp-stress", state: "expanded", page: "notify/otp-stress", h: 260, name: "frame-transient-otp-stress" },
        // p4 天气预报 / AI 额度 after 岛仔's weather-overview, weather-sunrise-sunset and ai-quota; long place names
        { scene: "weather-ref", state: "expanded", page: "weather/ref", h: 240, name: "p4-weather" },
        { scene: "weather-week", state: "expanded", page: "weather/week", h: 240, name: "p4-weather-week" },
        { scene: "weather-solar", state: "expanded", page: "weather/solar", h: 240, name: "p4-weather-solar" },
        { scene: "weather-extreme-week", state: "expanded", page: "weather/extreme-week", h: 240, name: "p4-weather-extreme-week" },
        { scene: "weather-extreme-solar", state: "expanded", page: "weather/extreme-solar", h: 240, name: "p4-weather-extreme-solar" },
        { scene: "quota-gemini", state: "expanded", page: "aiquota/gemini", h: 240, name: "p4-quota" },
        { scene: "quota-deepseek", state: "expanded", page: "aiquota/deepseek", h: 240, name: "p4-quota-balance" },
        { scene: "quota-gemini", state: "hint", h: 90, name: "p4-compact-quota-weather" },
        // 番茄专注 / 系统性能 / 系统托盘 (HX-Island#83), side by side with ref focus.png and device-status.png; the
        // stress shots: 100% CPU and memory, 1023.9 MB/s both ways, a very long proxy node
        { scene: "focus-idle", state: "expanded", page: "agenda/focus-idle", h: 240, name: "p3-focus-idle" },
        { scene: "focus", state: "expanded", page: "agenda/focus", h: 240, name: "p3-focus-run" },
        { scene: "focus-break", state: "expanded", page: "agenda/focus-break", h: 240, name: "p3-focus-break" },
        { scene: "sys", state: "expanded", page: "page:focus", h: 240, name: "p3-focus-empty" },
        { scene: "sys", state: "expanded", page: "top/top", h: 240, name: "p3-sys" },
        { scene: "sys-stress", state: "expanded", page: "top/full", h: 240, name: "p3-sys-stress" },
        { scene: "sys-off", state: "expanded", page: "top/top", h: 240, name: "p3-sys-off" },
        { scene: "tabs", state: "expanded", page: "hako/last", h: 260, name: "p3-sys-other" },
        { scene: "media", state: "expanded", page: "tray", h: 240, name: "p3-tray" },
        // the music page with what the mpris provider really sends: Studio's sung lines and volume; a blog page in the
        // browser, no cover, muted, a long title and a long line (lane p6, #94)
        { scene: "media-studio-real", state: "expanded", h: 240, name: "frame-music-studio-real" },
        { scene: "media-browser-muted", state: "expanded", h: 240, name: "frame-music-browser-muted" },
        // lane p7: the resident pill as 岛仔's compact.png (three near-full rings), with the weather, and stressed
        // (eight services, a 3-digit frost); the transients as their own small islands over the frame's page
        { scene: "p7-resident-ref", state: "hint", h: 90, name: "p7-resident-ref" },
        { scene: "p7-resident-weather", state: "hint", h: 90, name: "p7-resident-weather" },
        { scene: "p7-resident-stress", state: "hint", h: 90, name: "p7-resident-stress" },
        { scene: "p7-resident-ref", state: "expanded", page: "aiquota/p7-ref", h: 240, name: "p7-frame-quota" },
        { scene: "otp", state: "expanded", page: "notify/otp", h: 160, name: "p7-solo-otp" },
        { scene: "meeting", state: "focus", h: 240, name: "p7-solo-meeting", interrupt: true },
        { scene: "reminder", state: "focus", h: 160, name: "p7-solo-water", interrupt: true },
        { scene: "voice", state: "expanded", page: "voice/record", h: 160, name: "p7-solo-voice" },
        { scene: "approval", state: "focus", h: 200, name: "p7-solo-approval" },
        // 系统性能 as one stop: the tiles and every other source as a row of the list card, stressed
        { scene: "p7-sys-stress", state: "expanded", page: "top/full", h: 240, name: "p7-sys-stress" }
    ]

    function shotList() {
        return shots.map((s, i) => Object.assign({}, s, { theme: "dark",
            file: String(i + 1).padStart(2, "0") + "-" + s.name, wait: s.hover ? 900 : s.menu || s.chain || s.select || s.clipOpen || s.section ? 500 : 350 }))
    }
    function prepareShot(shot) {
        Theme.mode = shot.theme
        lightDesk = !!shot.light
        if (hub.setScene)
            hub.setScene(shot.scene)
        pager.reset()
        if (tray)
            tray.setPinnedIds(shot.pinned ? ["TelegramDesktop", "fcitx", "steam"] : [])
        shotController.card = shot.interrupt ? hub.top : ({})
        island.forcedState = shot.state
        island.forcedPage = shot.page || ""
        island.hintTime = "09:41" // the resident pill's clock and the top bar's, as in 岛仔's screenshots
        island.clockNow = new Date(2026, 10, 1, 9, 41)
        if (hub.pages !== undefined)
            hub.pages = shot.pages || ["music", "workbench", "focus", "weather", "quota", "stat", "tray"]
        height = shot.h
        if (shot.menu)
            Qt.callLater(() => openMenu(shot))
        if (shot.chain)
            Qt.callLater(openChain)
        if (shot.section)
            Qt.callLater(() => showSection(shot.section))
        if (shot.select)
            Qt.callLater(() => selectShelf(shot.select))
        if (shot.clipOpen)
            Qt.callLater(() => openClip(shot.clipOpen))
        if (shot.hover)
            Qt.callLater(() => hoverTray(shot.hover))
    }
    // the tray icon under a pointer (its disc, the line under the grid, its tooltip after the delay)
    function hoverTray(key) {
        const page = findByName(island, "trayPage")
        if (page)
            page.shotHoverKey = key
    }
    // the workbench on one section, as a tap on its switch does
    function showSection(id) {
        const page = findByName(island, "workbenchPage")
        if (page)
            page.section = id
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
        island.closeTrayMenu()
        const trayPage = findByName(island, "trayPage")
        if (trayPage)
            trayPage.shotHoverKey = ""
    }
}
