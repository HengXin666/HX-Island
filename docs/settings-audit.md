# Settings window audit

Every control in the settings window (qml/settings/), the config.json key it writes, who reads it and what changes on
the island. Each row is a row of `tests/tst_settings_audit.cpp` (`wiredLive`): the control's write goes through
SettingsController into config.json, and the test checks the reader sees the new value live (hub property after
applyConfig, the provider made / removed / rebuilt because its section changed, or the value IslandSurface reads
through the controller). Generated with the test rows from one table; keep them together.

| # | Section | Control | Widget | Key | Reader | Effect |
|---|---|---|---|---|---|---|
| 00 | 通用 | 主题 | SegmentedControl | `general.settings_theme` | SettingsWindow → Theme.mode | this window turns dark / light (island unchanged) |
| 01 | 通用 | 时间制式 | SegmentedControl | `general.clock_12h` | IslandSurface (SettingsController prefs, live) clockOpts.h12 | idle clock 2:05 instead of 14:05 |
| 02 | 通用 | 时段文字 | SegmentedControl | `general.period` | IslandSurface (SettingsController prefs, live) clockOpts.period | 下午 before the idle clock |
| 03 | 通用 | 显示秒数 | ToggleSwitch | `general.show_seconds` | IslandSurface (SettingsController prefs, live) clockOpts.seconds | idle clock shows :ss |
| 04 | 通用 | 日期常驻 | ToggleSwitch | `general.resident_date` | IslandSurface (SettingsController prefs, live) clockOpts.date | date beside the idle clock |
| 05 | 通用 | 开机启动 | ToggleSwitch | `general.autostart` | SettingsController → systemctl --user enable/disable hx-island.service | unit enabled at login |
| 06 | 通用 | 全屏时隐藏 | ToggleSwitch | `general.hide_fullscreen` | hub.general → ScreenManager hideFullscreen_ | island stays over fullscreen windows |
| 07 | 通用 | 展开速度 | SegmentedControl | `general.expand_speed` | hub.general → IslandSurface expandSpeed | no hover dwell before expanding |
| 08 | 通用 | 悬停切换页面 | ToggleSwitch | `general.hover_switch` | hub.hoverSwitch → ExpandedView | hovering a page glyph switches page |
| 09 | 外观与位置 | 形状 | SegmentedControl | `appearance.shape` | Config::islandShape → hub.islandShape | notch ↔ floating capsule |
| 10 | 外观与位置 | 显示屏 | SegmentedControl | `position.display` | hub.position → ScreenManager | island pinned to the primary screen |
| 11 | 页面管理 | 页面开关 (×13) | ToggleSwitch | `pages.enabled.weather` | hub.pagesEnabled → PageRegistry / IslandSurface pager | page leaves the pager and the settings sidebar |
| 12 | 页面管理 | 页面顺序 ↑↓ | IconButton list | `pages.order` | hub.pagesOrder → island.js pagePos | pager order |
| 13 | 页面管理 | 置物架页 | ToggleSwitch | `pages.enabled.shelf` | Config::enabled(shelf/clip) → createHub/applyConfig; IslandSurface shelfOn (drop zone) | off (default): no page, no drop zone, shelf + clip providers not running |
| 14 | 页面管理 | 收起时显示 · 时间 | ToggleSwitch | `general.show_clock` | hub.general → IslandSurface showItem → ResidentBar; the level from the osd provider's standing `battery` card (UPower DisplayDevice, none on a desktop) | item leaves the idle strip |
| 15 | 页面管理 | 收起时显示 · 电脑电量 | ToggleSwitch | `general.show_battery` | hub.general → IslandSurface showItem → ResidentBar | item leaves the idle strip |
| 16 | 页面管理 | 收起时显示 · 天气 | ToggleSwitch | `general.show_weather` | hub.general → IslandSurface showItem → ResidentBar | item leaves the idle strip |
| 17 | 页面管理 | 收起时显示 · AI 额度 | ToggleSwitch | `general.show_quota` | hub.general → IslandSurface showItem → ResidentBar | item leaves the idle strip |
| 18 | 页面管理 | 收起时显示 · 系统性能 | ToggleSwitch | `general.show_performance` | hub.general → IslandSurface showItem → ResidentBar | item leaves the idle strip |
| 19 | 页面管理 | 收起时显示 · 无线设备电量 | ToggleSwitch | `general.show_wireless` | hub.general → IslandSurface showItem → ResidentBar | item leaves the idle strip |
| 20 | 页面管理 | 收起时顺序 ↑↓ / 恢复 | IconButton list | `general.resident_order` | hub.general → ResidentBar order | idle strip order |
| 21 | 消息与提示 | 读取系统通知 | ToggleSwitch | `providers.notify.enabled` | Config::enabled → NotifyProvider made / removed | no notifications read |
| 22 | 消息与提示 | 接管系统通知 | ToggleSwitch | `providers.notify.takeover` | NotifyProvider (rebuilt) | island owns org.freedesktop.Notifications |
| 23 | 消息与提示 | 显示通知正文 | ToggleSwitch | `providers.notify.show_body` | NotifyProvider (rebuilt) | banner shows the body |
| 24 | 消息与提示 | 弹出横幅 | ToggleSwitch | `notify.enabled` | IslandSurface (SettingsController prefs, live) bannerCard | no banner drops down |
| 25 | 消息与提示 | 何时弹出 | SegmentedControl | `providers.notify.banner` | NotifyProvider (rebuilt) | banners even without takeover |
| 26 | 消息与提示 | 停留时长 | SegmentedControl | `providers.notify.banner_s` | NotifyProvider (rebuilt) | banner stays 12 s |
| 27 | 消息与提示 | 勿扰 | ToggleSwitch | `providers.notify.dnd` | NotifyProvider (rebuilt) | only critical banners |
| 28 | 消息与提示 | 验证码高亮 | ToggleSwitch | `providers.notify.otp` | NotifyProvider (rebuilt) | codes are ordinary notifications |
| 29 | 消息与提示 | 验证码隐藏 | Slider | `providers.notify.otp_hide_s` | NotifyProvider (rebuilt) | code card hides after 120 s |
| 30 | 消息与提示 | 系统状态 | ToggleSwitch | `providers.osd.enabled` | Config::enabled → OsdProvider made / removed | no volume / lock pills |
| 31 | 消息与提示 | 输入法切换 | ToggleSwitch | `providers.osd.input_method` | OsdProvider (rebuilt) | no input method pill |
| 32 | 消息与提示 | 蓝牙设备连接 | ToggleSwitch | `providers.osd.bluetooth` | OsdProvider (rebuilt) | no connect pill |
| 33 | 消息与提示 | 电源 | ToggleSwitch | `providers.osd.power` | OsdProvider (rebuilt) | no charging pill |
| 34 | 音乐 | 音乐氛围光 | ToggleSwitch | `music.ambient.enabled` | IslandSurface (SettingsController prefs, live) ambientOn | no glow while music plays |
| 35 | 音乐 | 位置 | SegmentedControl | `music.ambient.placement` | IslandSurface (SettingsController prefs, live) ambientPlace | glow on the screen edges |
| 36 | 音乐 | 样式 | Menu picker | `music.ambient.style` | IslandSurface (SettingsController prefs, live) ambientStyle | 节拍涟漪 style |
| 37 | 音乐 | 强度 | Slider | `music.ambient.intensity` | IslandSurface (SettingsController prefs, live) ambientIntensity | dimmer glow |
| 38 | 音乐 | 颜色 | SegmentedControl | `music.ambient.color` | IslandSurface (SettingsController prefs, live) ambient colors | custom colour instead of the cover's |
| 39 | 音乐 | 自定义颜色 | swatches | `music.ambient.custom_color` | IslandSurface (SettingsController prefs, live) ambient colors | glow in that colour |
| 40 | 专注与健康 | 专注时长 | Slider | `providers.agenda.focus_work_min` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 41 | 专注与健康 | 休息时长 | Slider | `providers.agenda.focus_break_min` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 42 | 专注与健康 | 喝水提醒 | ToggleSwitch | `providers.agenda.water_enabled` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 43 | 专注与健康 | 提醒间隔 | Slider | `providers.agenda.water_interval_min` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 44 | 专注与健康 | 每日目标 | Slider | `providers.agenda.water_goal` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 45 | 专注与健康 | 提醒时段 · 起 | TextField HH:MM | `providers.agenda.water_from` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 46 | 专注与健康 | 提醒时段 · 止 | TextField HH:MM | `providers.agenda.water_to` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 47 | 专注与健康 | 久坐提醒 | ToggleSwitch | `providers.agenda.sit_enabled` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 48 | 专注与健康 | 久坐时长 | Slider | `providers.agenda.sit_min` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 49 | 专注与健康 | 午休不提醒 | ToggleSwitch | `providers.agenda.nap_quiet` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 50 | 专注与健康 | 午休时间 · 起 | TextField HH:MM | `providers.agenda.nap_from` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 51 | 专注与健康 | 午休时间 · 止 | TextField HH:MM | `providers.agenda.nap_to` | AgendaProvider (rebuilt) | timer / reminder follows the new value |
| 52 | 置物架 | 记录剪贴板 | ToggleSwitch | `providers.clip.enabled` | Config::enabled → ClipProvider made / removed | no clipboard history |
| 53 | AI 额度 | DeepSeek | TextField | `providers.aiquota.deepseek_key_file` | AiQuotaProvider (rebuilt) | accounts read from that path |
| 54 | AI 额度 | Claude | TextField | `providers.aiquota.claude_dir` | AiQuotaProvider (rebuilt) | accounts read from that path |
| 55 | AI 额度 | Codex | TextField | `providers.aiquota.codex_dir` | AiQuotaProvider (rebuilt) | accounts read from that path |
| 56 | AI 额度 | 喜鹊 | TextField | `providers.aiquota.magpie_dir` | AiQuotaProvider (rebuilt) | accounts read from that path |
| 57 | AI 额度 | CC Switch | TextField | `providers.aiquota.ccswitch_db` | AiQuotaProvider (rebuilt) | accounts read from that path |
| 58 | AI 额度 | 读取本机来源 | ToggleSwitch | `providers.aiquota.local` | AiQuotaProvider (rebuilt) | local sources skipped |
| 59 | 日程 | 会议提前 | SegmentedControl | `providers.agenda.meeting_lead_min` | AgendaProvider (rebuilt) | meeting reminder 15 min before |
| 60 | 日程 | CalDAV 地址 | TextField | `providers.agenda.caldav_url` | AgendaProvider (rebuilt) | events from that calendar |
| 61 | 日程 | .ics 文件 | list editor | `providers.agenda.ics` | AgendaProvider (rebuilt) | events from those files |
| 62 | 天气 | 自动定位 | ToggleSwitch (only while no city is saved) | `providers.weather.auto_locate` | WeatherProvider (rebuilt) | the desktop's location (xdg portal, never the IP) |
| 63 | 天气 | 城市 · 使用 | Button in city list | `providers.weather.city` | WeatherProvider (rebuilt) (+ lat / lon) | weather for that city |
| 64 | 天气 | 城市 · 添加 / 移除 | list editor + search | `providers.weather.cities` (+ city / lat / lon of the added one, one write) | WeatherProvider (rebuilt): the first saved when none is selected | an added city is the island's weather at once |
| 65 | 消息与提示 | 展开后显示账号栏 | ToggleSwitch | `messenger.rail` | IslandSurface (SettingsController prefs, live) msgRailOn | no WeChat / QQ rail beside the open island |
| 66 | 消息与提示 | 来消息时岛边亮起 | ToggleSwitch | `messenger.edge_light` | IslandSurface (SettingsController prefs, live) msgLightOn | no light along the island when a message arrives |
| 67 | 外观与位置 | 不透明度 | Slider | `appearance.opacity` | IslandSurface (SettingsController prefs, live) bodyAlpha | the island's black body at 70 % (content stays opaque) |
| 68 | 通用 | 展开方式 | SegmentedControl | `general.expand_on_click` | IslandSurface (SettingsController prefs, live) expandOnClick | resting the pointer no longer opens the island; a click does |
| 69 | 通用 | 翻页箭头 | ToggleSwitch | `general.page_arrows` | IslandSurface (SettingsController prefs, live) → ExpandedView showArrows | no ‹ › on the open island |

## Removed (nothing reads them; no greyed 暂未支持 rows any more)

界面语言 `general.language`, 时区 `general.timezone`, 游戏全屏防误触 `general.game_guard`, 截图录屏隐藏, 展开方式 `general.expand`,
放宽细线 `general.wide_strip`, 自动避让 `general.auto_avoid` / `avoid_browsers` / 自定义应用, 兼容渲染 `general.render_compat`,
大小 `appearance.size`, 极简刘海 `appearance.minimal`, 停靠, 水平位置 `position.offset`, 顶栏适配 `position.panel_fit` /
显示方式 `position.panel_mode`, 岛上歌词 / 展开歌词 / 歌词偏移 / 浏览器媒体 `music.*lyrics*` `music.browser_media`, 手动添加音乐应用,
每次记录 `providers.agenda.water_cup_ml` (the goal is in cups), 待办 CalDAV `tasks.caldav_*`, 提醒方式 `notify.system`,
提示音 `notify.sound`, 消息亮光 `notify.glow`, 微信 / 企业微信 / 飞书 / 钉钉 `notify.apps.*`, 仅验证码 / 避让弹码 / 同步邮件 `mail.*`,
添加邮箱, 日程自动同步 `calendar.auto_sync`, 添加日历 (dead button), 温度监测 `performance.temperature`, 性能页默认 `performance.page`,
常驻样式 `wireless.style`, 常驻设备 `wireless.pick`, 时光岛快捷入口 `time_island.shortcut`, 隐藏入口 `pages.hidden` (a page that is off
now leaves the sidebar by itself).

## Moved

HX 应用 → 页面管理 (a page like the others); 邮箱 → 消息与提示 › 验证码; 系统性能 / 无线设备 常驻 → 页面管理 › 收起时显示;
电源提示 → 消息与提示 › 状态提示. A feature's section (音乐, 专注与健康, 置物架, AI 额度, 日程, 天气) shows only while its page is on.

## 岛上对照 (parity shots)

Every row above whose effect is something the island shows has a pair of shots in the CI `island-shots` artifact,
`<theme>-P<row>a-<name>.png` (default) and `P<row>b` (that one value changed through `IslandSurface.overrides`,
the same code path `pref()` / the hub values take): 01 02 03 04 09 11 12 14 15 16 17 20 24 65 67 69 (qml/ShotStage.qml
`parity`). The other rows change behaviour, not a still frame (timing 07 08 68, a process 05 06 10, a provider's
data 21–33 40–64, this window 00) and are covered by `wiredLive`. 音乐 (34–39) is its own change.
