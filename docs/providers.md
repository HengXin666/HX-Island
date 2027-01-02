# Providers (islandcore)

每个 provider 一张表: 数据从哪来, 什么会唤醒它, 空闲时做什么; 空闲 = 岛收起且没有事件进来; 空闲时没有任何周期定时器, 下表「空闲唤醒」一栏就是全部唤醒源

代码在 `src/providers/`, 契约见 `contract.md`, 配置见文末

## 总览

| provider | 卡片 | 空闲唤醒 | 只在展开时 |
|---|---|---|---|
| mpris | `mpris/<player>` media | D-Bus PropertiesChanged, Seeked, NameOwnerChanged | - |
| pxy | `pxy/main` toggle | SSE `state` / `groups` 事件, 服务端 15 s 心跳注释行; 守护进程不在时退避重连 (2 s 翻倍到 5 min) | SSE 加 `traffic` 主题 (每秒一条) |
| voice | `voice/recording` voice | level socket 数据报 (只在按住说话时有); 最后一个数据报后 600 ms 单次定时器 | - |
| webx | `webx/services` stat, `webx/reminder/<id>` reminder | 下一个提醒到点的单次定时器; logind PrepareForSleep(false) | 立即读一次, 之后每 15 s 读 `/api/snapshot` (ETag, 多数是 304) 和 `/api/reminders` |
| hako | `hako/backup` stat | `~/.local/state/hako/` 目录与 state.json / history.json 的 inotify (500 ms 合并) | 展开时跑一次 `hako status --json` |
| top | `top/system` stat | 无 | 展开时跑一次 `hx-top --json problems` (两次至少隔 10 s) |
| dbus | `dbus:<name>/<id>`, `dbus:push/<id>` | NameOwnerChanged, 各 APP 的 `Changed`, 方法调用 Register / Push; Push 卡片的 ttl 单次定时器 | - |
| net | `net/total` stat (物理网卡合计 ↑/↓) | 无 | 每秒读一次 `/proc/net/dev`; 收起即停, 卡片也消失 (不显示过时的速率) |
| agenda | `agenda/today` agenda (今天的页), `agenda/focus` progress (专注时), `agenda/remind/<id>` reminder | 下一个到点的单次定时器 (待办, 会前, 专注结束, 饮水); todos.json 与日历文件 / 目录的 inotify (250 ms 合并); 专注时进度环的单次步进 (阶段的 1/120, 5 到 60 s); 本地零点一次; logind PrepareForSleep(false) | 刷新时间线的「现在 / 下一个」; 配了 CalDAV 时读一次 (两次至少隔 15 min) |
| weather | `weather/now` weather, `weather/rain` reminder | 下雨提醒的单次定时器 (到点出卡, 雨开始一小时后收卡) | 展开时读一次 Open-Meteo (两次至少隔 15 min, 失败按 15, 30, 60 min, 2 h 退避) |
| notify | `notify/inbox` notify (按应用的未读), `notify/otp` otp (验证码) | 监视连接上的 Notify 调用, 通知服务的回复与 NotificationClosed / ActionInvoked; 通知服务换主人 (NameOwnerChanged); 验证码卡的单次隐藏定时器 | - |
| shelf | `shelf/files` shelf (有文件时才有) | 无 (只在拖入, 点按时动) | 展开时查一次每个文件还在不在 |
| clip | `clip/history` clip (Klipper 在或有固定时) | Klipper `clipboardHistoryUpdated` 只置脏标记; 服务出现 / 消失 (NameOwnerChanged) | 展开时若脏就读一次 `getClipboardHistoryMenu` |
| aiquota | `aiquota/all` quota (Claude Code / Codex / DeepSeek / 喜鹊账号 / CC Switch 与中转 额度) | statusline 文件与 Codex sessions 目录的 inotify (1.5 s 合并); 下一个重置时刻的单次定时器; 本机来源只在启动时问一次, 没有后台定时器 | DeepSeek 配了 key 文件时查一次余额, 本机来源重问一次 (两次至少隔 60 s) |
| osd | `osd/notice` osd (系统提示, 最新一条) | pactl subscribe 的输出行, ScreenBrightness / fcitx CurrentIM / UPower / BlueZ 信号, evdev LED 事件; 卡片的单次定时器 (1.5 s, 电源与蓝牙 3 s); pactl 退出后的单次重启 (2 s 翻倍到 5 min), 插键盘后的单次重扫 | - |

启动时每个 provider 各读一次 (mpris ListNames + GetAll, pxy 发现 + 连流 + GET groups, webx snapshot + reminders, hako status, dbus ListNames); top 启动时不读

## mpris

- 会话总线上所有 `org.mpris.MediaPlayer2.*` (Studio 是 `org.mpris.MediaPlayer2.hxloli_studio`); 只显示 Playing / Paused 的播放器, 播放中 urgency 1, 暂停 0
- 标题, 艺术家, 封面 (`mpris:artUrl` 原样给 icon), 时长来自 Metadata; Position 不在 PropertiesChanged 里, 所以只在 GetAll, Seeked, 以及播放状态或曲目变化后单独 Get 一次
- `CanSeek` 且时长已知时多一个 `seek` 动作: `activate("seek:<毫秒>")` 调 `SetPosition(mpris:trackid, 微秒)`, 没有 trackid 时按当前位置换算成相对 `Seek`
- Metadata 带 `hxloli:lyricsShown` (只有 HXLoLi Studio 发) 时多一个桌面歌词开关: 开着是 `lyrics-off` (style primary), 关着是 `lyrics-on`; 点了往 Studio 的单实例套接字 (`hxloli-studio-$USER`) 写一行 `lyrics off` / `lyrics on`, 开关等 Studio 的 PropertiesChanged 回来才变. 开关是音乐页控制行右端的「歌词」药丸 (字幕图标 + 字样, 开着白底), 播放和暂停时都在; Studio 1.4.0 起才发这个键
- 岛上歌词: Studio 的 MPRIS 名一上总线就往它的单实例套接字写一行 `lyrics watch` 并保持连接 (studio_lyrics.h); Studio 先回当前一行 JSON `{title, prev, line, next, translation}`, 之后每换一句推一行, 由它的播放时钟在下一句开始时醒, 岛这边不计时不轮询. 行写进 Studio 卡 (或标题相同的卡: 博客音乐页在浏览器里放, Studio 替它唱词时) 的 `detail.lyrics {prev, line, next, translation?}`; 连不上 (套接字还没起) 就在播放状态或曲目变时再连, 连上却一句不回就是 1.5.0 以前的 Studio, 直到它重启不再问; Studio 离开总线就清掉
- 音量: 播放器有 `Volume` 且 `CanControl` 时多一个 `volume` 动作 (标签 `音量 62%`, 图标 volume-x / volume-1 / volume-2) 和 `detail.volume` (0..1); `activate("volume")` 静音或回到上次有声的音量, `volume:+5` / `volume:-5` 按百分比步进 (音乐页音量键的滚轮), `volume:40` 直接设, 都是 Properties.Set(Player, Volume); 键随播放器的 PropertiesChanged 变
- 不推进度: 卡片带 positionMs / positionAt / rate, 界面自己外推 (contract.md)
- 动作: previous (CanGoPrevious 时), play-pause, next (CanGoNext 时)
- 打开完整 APP: CanRaise 就调 `Raise` (播放器本来就在跑, 不再冷启动一个 AppImage); 否则 Studio 用最新的 `~/Apps/HXLoLi_Studio*.AppImage`, 其他播放器用 DesktopEntry 对应 .desktop 的 Exec

## pxy

- 发现: 依次试 `127.0.0.1:19090`, `127.0.0.1:19390` 的免鉴权 `GET /api/v1/system/info`, 要求 `features` 含 `client` (老版本没有该字段时也接受)
- 令牌: `client_token_file` 指的文件; 读不到时 19090 用 `~/.local/share/hx-pxy/client-token`, 19390 用 `~/.local/share/hx-pxy-client/client-token`; 只放内存
- 状态流用 `GET /api/v1/client/events?topics=state,groups` 而不是任务单写的 `/api/v1/events`: 后者只推 `{revision, kind, id}`, 拿到后还得再 GET `/status`; 前者直接推完整 `/status` 和组, 且不订 traffic 时服务端不起每秒采样 (hx-pxy `internal/api/client_events.go`)
- 连上后 GET 一次 `/api/v1/client/groups` (流只在变化时推 groups); 节点 = 第一个不隐藏, 非 GLOBAL 的 select 组的 `now`, 与 Qt 客户端 `backend_probe.cpp` 同一挑法, 延迟取该成员的 `delay`
- 展开: 重连并加 `traffic` 主题, 卡片 value 显示 ↑/↓ 速率; 收起: 重连去掉 traffic, 清掉速率
- 动作: `system-proxy` → `PUT /system-proxy {"enabled": 取反}`, `tun` → `PUT /tun` (TUN 不可用且未开时不给), `fastest` → `POST /groups/{组}/best {}` (守护进程测整组并选最快); 返回的新 `/status` 或优选结果直接更新卡片
- 开着代理或 TUN 但数据面没在跑 → urgency 2; 断线后卡片留着显示「未连接」
- 所有本机请求的 QNetworkAccessManager 都设 NoProxy, 不走 hx-pxy 自己设的桌面代理

## voice

- 数据报格式 (wxv-ime `src/wxime/level.py`): 每个数据报是一块录音的音量, 每字节一格 20 ms, 0..255 对数刻度; 只在按住说话时发; 卡片 level = 数据报里最大的那格 / 255
- 第一个数据报出卡片 (urgency 2, 岛自动展开), 之后只发 `levelChanged`, 最后一个数据报 600 ms 后单次定时器收卡片
- 注意: `wxv-level.sock` 是 fcitx5 wxv-addon 自己 bind 的 SOCK_DGRAM 接收端 (`native/fcitx5-addon/src/ui.cpp` 先 unlink 再 bind); 数据报 socket 只有一个接收者, 岛再 bind 同一路径会把浮窗波形抢走 (谁后启动谁赢); 所以岛默认 bind `$XDG_RUNTIME_DIR/wxv-level.island.sock`; wxv-ime 的 `LevelTap.feed` 在这个路径存在时把同一个数据报再 sendto 一份 (非阻塞, 不存在或拒收时至多每秒重看一次); 配置 `voice.socket` 可改, 改了就收不到 wxv-ime 的数据

## webx

- 地址 `http://127.0.0.1:36000`, 令牌 `~/.hxwebx/agent-token` (HX-webx `server/src/index.ts` 的 HOST_TOKEN_PATH), 每次请求时读文件
- 服务卡: `GET /api/snapshot` 带 If-None-Match; 显示 在线/总数, 未读, 异常数, 下次提醒时刻; failed 或 circuitOpen > 0 → urgency 2, 有未读或异常 → 1. 第一次读到之前没有卡片, 之后断线显示「未连接」
- 提醒: 启动时和展开时读 `/api/reminders`, 岛自己按 HX-webx `server/src/reminders.ts` 的语义排程 (`reminder_scheduler.cpp`): 到期判据只有 `now - lastFiredAt >= interval` (从没响过用 createdAt), 错过的只补一次并从现在重新计时, 卡片开着时不叠发; 只挂一个单次定时器在最近的到期时刻 (PreciseTimer), 系统睡眠唤醒后按墙钟重算
- 到点出 urgency 3 reminder 卡片, 动作: done (关卡片, 停声音), snooze (10 分钟后再响, 之后回到间隔), silence (只停声音, 卡片留着); done 和 silence 对 webx 来源且 `deliver` 为 `webx` 的提醒还会 `POST /api/reminders/:id/silence` (`island` 的 webx 不出声, 不发)
- 声音: 按 paplay → pw-play → aplay → mpv → ffplay 找第一个, QProcess 播放, silence / done 时 TERM, 500 ms 后还在就 KILL
- 谁来响看每条提醒的 `deliver` (HX-webx `GET /api/reminders` 的字段, 面板「提醒方式」; 没有这个字段按 `webx`):
  - `webx` (系统通知): webx 自己按同样的时刻 notify-send 并放声音; 为了不响两遍岛默认不出声 (`webx.sound_for_webx: false`), 只出卡片, 不写回
  - `island` (灵动岛): webx 不弹通知不放声音也不记次; 岛出卡片并自己放声音 (不看 `sound_for_webx`), 卡片出来的同一拍 `POST /api/reminders/:id/fired` `{"at": <本次触发的毫秒时刻>}`, webx 据此记 lastFiredAt 并 fireCount + 1; snooze 后再响也各写回一次
- 写回失败 (webx 断线) 不重试: 岛在内存里记自己的触发时刻, 与 webx 的取较新者; 岛重启时 webx 还是旧时刻, 过期的那条会马上补响一次
- 回退: 启动时 webx 读不到提醒且之前也没读到过, 改用本地 `~/.config/hx-island/reminders.json` (与 webx 的 reminders.json 同一格式 `{version: 1, reminders: [...]}`); 文件不存在时写入机主现在那条喝水提醒: 40 分钟, 「该喝水啦～」, 「主人，再不喝水皮肤会变差的哦！现在去接一杯吧～」, `complete.oga`, 和 webx 里一样 `enabled: false`. 本地来源的提醒岛自己出声, 每次触发把 lastFiredAt / fireCount 写回该文件 (0600); 已经读到过 webx 列表后 webx 断线, 继续按最后一份 webx 列表排程

## hako

- `~/.local/bin/hako status --json` (HX-Hako `docs/cli-json.md`), 异步 QProcess; 同时只跑一个, 跑的时候再来的请求合并成跑完后再跑一次
- 触发: 启动一次, 展开一次, `~/.local/state/hako/` 变化 (500 ms 合并; 自己读完后 2 s 内的变化忽略, 防 status 写缓存引起的回环; 原子改名会丢文件监视, 每次读完重挂)
- 卡片: value 上次备份 (`last_auto.at`, 没有用 `head.date`), subtitle 最新 good, 暂停原因, 失败; paused 或上次自动备份 failed 或手动备份失败 → urgency 2
- 「suspect」: status 的 JSON 里没有可疑快照这个字段 (只有 history 里的 state), 这里没算, 只看 paused 与 failed
- 动作 backup-now: `hako capture --json`, 进行中 active 且隐藏按钮, 结束后再读 status; 打开 `~/Apps/HX-Hako.AppImage`

## top

- 只在展开时跑, 两次至少隔 10 s. CPU 取 `/proc/stat` 两次求差, 内存读 `/proc/meminfo`
- 问题数: 跑 `hx-top --json problems --sample-ms 1000` (配置的 `top.command`, 否则 PATH 上的 `hx-top`, 否则最新的 `~/Apps/HX-Top*.AppImage`: 同一个二进制, `--json` 不要显示器), 它的 1 s 采样窗口就是 CPU 窗口; 用 AppImage 时两次至少隔 60 s (每次要挂载镜像). 都没有时窗口 500 ms, 卡片不显示问题数
- 有问题 urgency 1; 打开最新的 HX-Top AppImage

## dbus

- 见 contract.md 的 D-Bus 一节; Cards() 异步调用, 返回和上次相同就不发 cardsChanged
- Push 卡片的动作被点后在 `/org/hx/Island1` 上发 `Activated(cardId, actionId)` 让推送方知道

## agenda

- 一切到点的事都是一个 `Reminder`, 交给同一个 `ReminderEngine` (和 webx 的喝水提醒同一套: 单次定时器, 错过的合成一次, 未答的不叠, 10 分钟后再响, 静音); Reminder 多了 `at` (一次性的时刻), 时间窗 `windowFrom/windowTo`, `notBefore`, 入会链接 `url`
- 待办: `todos.json` (`todos_file`), 单次 / 每天 / 每周几; 到点出 urgency 3 卡 (完成, 10 分钟后, 静音), 响过后排下一次; 睡过头的重复待办一小时内补响, 更早的跳过; 单次待办没响就一直等着响
- 加待办: 页上的输入框 (`answer`), 或 `hx-island todo add "写周报" --at 15:00 [--date | --daily | --weekly mon,wed,fri]`, `hx-island todo add "每周一三五 20:00 健身"`; CLI 写 todos.json, 岛自己监视重读. `todo list | done <id> | rm <id> | import <file.ics>`
- 日历: `ics` 里的文件或目录 (默认 `$XDG_CONFIG_HOME/hx-island/calendars/*.ics`) 加可选 `caldav_url` (只读; REPORT calendar-query, 以 `.ics` 结尾的订阅地址用 GET; Basic 凭据在 `caldav_credentials_file`: 一行 `user:password` 或 `{"user","password"}`); CalDAV 只在岛展开时读, 两次至少隔 `caldav_min_gap_min` (不少于 15), 上次的结果缓存在 state 目录, 重启后先用; 支持 RRULE (DAILY / WEEKLY+BYDAY / MONTHLY / YEARLY, INTERVAL, COUNT, UNTIL), EXDATE, RECURRENCE-ID, CANCELLED; 同 UID 同开始, 或同标题同开始, 算一个
- 会议: 开始前 `meeting_lead_min` (5) 分钟出卡; 事件有 URL, 或地点 / 描述里有会议链接 (Zoom, Meet, Teams, 腾讯会议, 飞书, Webex, 钉钉) 时, 卡的主按钮是「加入会议」(xdg-open)
- 专注: 番茄 `focus_work_min` / `focus_break_min` (25 / 5); 专注中 `agenda/focus` 是 progress 卡, 收起的黑丸显示计时图标和进度环; 专注结束出卡并自动开始休息, 休息结束再出卡; 状态在 `state_file`, 重启接着算
- 饮水: `water_enabled` (默认关, 页上点「饮水提醒」开关), `water_goal` 杯, 每 `water_interval_min` 分钟, 只在 `water_from`–`water_to` 之间; 卡上「喝了」记一杯, 页上 +1 和撤销上一杯; 喝够了今天不再响. webx 自己的喝水提醒 (现在是关的) 和这个是两个, 不要都开
- `agenda/today` 的 `detail`: `day`, `items` (每行 `kind` todo / event / focus, `time`, `end`, `title`, `sub`, `done`, `state` past / now / next / later, `startAt` (ms, 页面的「N 分钟后」), `action`), `todosDone` / `todosTotal` (页头的 1/3), `water` (`enabled`, `count`, `goal`, `intervalMin`, `window`, `next` 下次提醒 HH:mm, 达标或时段外为空), `focus` (`phase`, `progress`, `startedAt`, `endsAt`, `until`, `totalMin`, `workMin`, `breakMin`, `rounds`), `error` (输入框的错); `agenda/focus` 的 `detail` 同 `focus`, 专注页和收起胶囊按 `endsAt` 自己倒数 mm:ss (只在显示时每秒走); fixtures 用 `leftSec` / `inMin` 代替绝对时间; 动作 `focus-start`, `focus-stop`, `water-drink`, `water-undo`, `water-toggle`, `done:<id>`, `delete:<id>`, `join:<key>`

## weather

- 地点 (#152), 按顺序: 选中的城市 (`city` + `lat` / `lon`, 设置窗口添加或点选时写; 只有 `city` 就用 Open-Meteo 地理编码, `language=zh`); 没选中时用 `cities` 的第一个 (`[{name, label, lat, lon}]`, 设置窗口的城市列表). **只要有任何城市就绝不定位.** 没有城市且 `auto_locate: true` 时用桌面自己的位置: xdg-desktop-portal 的 Location 门户 (后面是 GeoClue, 由 KDE 的定位权限决定, accuracy=City, 只读使用, 6 h 内不再问); 取不到就不猜, 卡片 subtitle「请在设置里添加城市」. IP 定位已删除. 所有天气 / 地理编码请求都直连 (`QNetworkProxy::NoProxy`), 不走系统代理出口. 旧的 `ip_locate` / `ip_urls` 和写坏的 `cities: null` 在启动时迁移一次 (`Config::migrateWeather`)
- 没设地点 (没有 `lat` / `lon`, `city` 空, `cities` 空, `auto_locate` 关): 不发任何请求 (地理编码, 定位, 预报都不发), 也不显示旧的缓存; 卡片 `weather/now` 的 `detail` 只有 `unset: true`, subtitle「未设置城市」, 动作 `settings:weather`「去设置」. 天气页显示「未设置城市」和「去设置」; 这个动作不进 provider, hub 发 `settingsRequested("weather")`, 岛打开设置窗口的「天气」
- 单位 `units`: `celsius` (默认) 或 `fahrenheit` (预报请求加 `temperature_unit=fahrenheit`); 缓存记着单位, 换了单位等同换了地点
- 预报: 一次 `GET /v1/forecast` (`timeformat=unixtime`, `timezone=auto`): current 温度, 体感, 湿度, 风速风向, WMO 天气码, 是否白天; daily 七天的最高最低, 天气码, 最大降水概率, 日出日落; hourly 未来 24 h 的降水概率, 降水量, 天气码
- 只在展开时读 (与 top 一样, 启动时不读); 两次至少隔 `min_gap_ms` (15 min); 失败 (断网, 超时 10 s, Open-Meteo 的 `{"error": true}` 如每日限额) 后间隔按 15, 30, 60 min 翻倍, 最多 2 h; 成功清零
- 缓存 `$XDG_CACHE_HOME/hx-island/weather.json`: 地点, 单位和 Open-Meteo 原样的回复, 带读取时刻; 启动时只读缓存出卡 (不联网), 页面写「几点更新」, 上次读失败时标出来. 换了 `city` / `lat` / `lon` / `units` 时旧缓存照显示, 第一次展开马上重读
- 卡片 `weather/now`: kind `weather`, urgency 0 (只在展开里), value 温度, icon 天气图标 (HX-UI-Qt 的 Lucide 天气图标), `detail` 见 contract.md
- 下雨提醒 `weather/rain`: 每次读到预报 (以及启动时 3 h 内的缓存) 在逐小时预报里找 12 h 内第一个降水概率 >= `rain_threshold` (50 %) 且有雨雪的小时; 现在已经在下就不提醒. 只挂一个单次定时器, 在开始前 `rain_lead_min` (60 min) 出卡 (已经不到 60 min 就马上出), 雨开始一小时后同一个定时器收卡. kind reminder, active, urgency 1: 收起的岛显示伞和「14:00 前后有雨」, 不自动展开, 不出声; 「知道了」关掉, 同一场雨之后不再提醒
- `pill: true`: 提示小黑丸  在时间旁显示天气图标和温度, 用的是缓存里的值, 不为它联网

## notify

- 只读: 自己开一条 libdbus 私有连接, 调 `org.freedesktop.DBus.Monitoring.BecomeMonitor` 变成监视者, 之后不再发任何消息, 不占名字; KDE (plasmashell) 照常当通知服务, 岛不替换它也不改它的设置. QtDBus 的连接不能做监视者 (它会替收到的调用回错误, 总线就把监视者踢掉), 所以只这里直接用 libdbus (`dbus-1`)
- 匹配: 所有 `Notify` 调用; 通知服务主人 (`GetNameOwner org.freedesktop.Notifications`, 之后 NameOwnerChanged 时重建监视连接) 发出的方法回复 (拿到它给的 id) 和 `NotificationClosed`, `ActionInvoked` 信号
- 应用: `desktop-entry` 提示, 没有时按发送者进程 (`GetConnectionUnixProcessID`, 与 Plasma 同一做法) 找 desktop entry; 名字取 `x-kde-display-appname` > desktop entry 的 Name > app_name; 图标取 desktop entry 的 Icon (`app:<名字>` 或文件路径) > app_icon; `transient` 的通知 (音量之类) 和 `ignore` 里的应用不算
- 已读: 用户在 Plasma 里关掉或点了它 (NotificationClosed 原因 2, ActionInvoked), 应用自己撤回 (原因 3, QQ 看过会话就撤), 或在岛上点了那个应用 / 全部已读; 只是弹窗超时 (原因 1) 仍算未读. 每个应用最多记 99 条
- 卡片 `notify/inbox` (kind notify, urgency 1): 最新那个应用的图标和名字, value 是总未读, `items` 是每个应用 `{app, name, icon, unread, rows}`, rows 是最近 3 条 `{id, summary, body, at}`; body 默认为空 (`show_body: true` 才给), 验证码在 summary / body 里一律打码 (`4****0`); `detail.bodyHidden` 为真时页头写「正文已隐藏」
- 点一个应用: 它最新一条带 `default` 动作的通知走 Plasma 的 `org.kde.NotificationManager.InvokeAction(id, "default")` (应用自己打开对应会话); 没有这个动作或不是 Plasma 时按 desktop entry 启动 (`kioclient exec` / `gio launch` / `gtk-launch`, 单实例应用会把已有窗口叫出来); 之后这个应用记为已读. Wayland 下应用拿不到激活令牌时 KWin 可能只让任务栏闪一下
- 验证码: summary + body 里离关键字 (验证码 校验码 动态码 确认码 code OTP passcode PIN ...) 40 个字以内的 4 到 8 位数字, 或带数字的大写字母数字串; 价格, 日期里的年份, 时间, 手机号不算. 出 `notify/otp` (kind otp, urgency 2, value 是完整的码), 动作 `copy` (复制) 和 `dismiss`; `otp_hide_s` 秒 (默认 60, 可设 30 / 300) 后自己消失, `detail.hideSec` 带上这个秒数, 页面从 updatedAt 倒数「N 秒后隐藏」 (只在页面在屏上时每秒走一次). 复制: 岛进程里用 QClipboard (点击刚发生, Wayland 允许设剪贴板), 带 `x-kde-passwordManagerHint: secret` 不进 Klipper 历史; 没有 GUI 时走 Klipper `setClipboardContents`
- 横幅 `notify/banner` (kind banner, 不是页面也不是收起的活动, 是岛的一个状态): 每条通知都从刘海往下长出来 (同一条轮廓和肩膀, 岛仔 notice 宽 334, 展开后 419), 显示应用图标和名字, summary, **完整正文** (`detail.rich`: `safeRichText` 把标记转成安全的 StyledText, 只留 b i u br 和 http/https/mailto 链接, 其余标签丢掉只留文字, script/style 连内容一起丢, 裸链接自动可点; 验证码照样打码), 图片 (`image-data` 转成 256 px 以内的 PNG data URL, 或 `image-path`), 以及通知自带的动作 (`act:<key>`, 有 `default` 时多一个「打开」)
- 横幅时长: 应用给了 expire_timeout 就用它; 0 或紧急 (urgency 2) 一直留着直到点掉; 否则 `banner_s` (默认 6 秒) 加每字 60 ms, 最多 20 秒. 指针停在上面或点开时暂停倒计时, 页面倒数到 0 发 `expire:<id>`. 点横幅展开全文 (超过 260 px 在里面滚动)
- 动作回到应用: 镜像模式 (Plasma 是通知服务) 走 `org.kde.NotificationManager.InvokeAction(id, key)`, Plasma 再发 ActionInvoked 给应用; 接管模式由岛自己发 `ActionInvoked` 和 `NotificationClosed(id, 2)`. 「关闭」只在岛上收起 (镜像模式下不去关 Plasma 的弹窗)
- 勿扰: Plasma 的 `Inhibited` 属性 (只读, 听 PropertiesChanged) 或 `dnd: true` 时只有紧急通知出横幅, 其余只进消息页. 新通知直接顶掉旧横幅 (旧的在消息页里), 紧急横幅在前时新的排队, 数量显示为 +N
- 接管系统通知 (`takeover: true`, 默认关): 只在 `org.freedesktop.Notifications` 没人占时 (DontQueue, DontAllowReplacement) 注册成通知服务, 不排队不抢; Plasma 在跑时岛仍是镜像, 两边都会弹. 要只看岛上的, 先在 Plasma 里关掉通知弹窗 (或不让它占这个名字), 岛不改 Plasma 的任何设置. 岛退出时放掉名字
- 消息页: 仍按应用分组列未读, 动作 `dismiss:<id>` 关掉一条, `clear` 全部已读; `show_body` 打开时行里带 `rich`
- 收起的岛: 验证码排在授权之后 (`key` 图标, 「验证码 4****0」), 未读排在最后 (应用图标, 应用名, 未读数); 验证码卡即使那个应用在前台也弹出

## shelf

- 把文件拖到屏幕顶边中间 (岛空闲时那条 160x4 的热区, 或岛本身) 岛就长成投放目标「松手放进置物架」, 松手后打开置物架页. 只存路径 (`$XDG_DATA_HOME/hx-island/shelf.json`, 0600), 不复制文件; 同一个文件再拖进来只是挪到最上面
- 页面 (照岛仔): 一排文件卡, 一屏 5 张, 多了用滚轮或两边的箭头翻; 卡上是图片本身的缩略图, 不是图片就用图标主题的类型图标, 都没有就是字形加扩展名角标 (PDF 红, 文档蓝, 表格绿 ...); 名字最多两行, 下面是大小. 点一下选中, 双击打开, 悬停时右上角 x 移除 (只删引用, 文件不动), 提示里是完整路径. 选中几个后拖出去, 一起作为 `text/uri-list` 给别的 APP, 底部有 打开 (`QDesktopServices`) / 定位 (`org.freedesktop.FileManager1.ShowItems`, Dolphin 选中它) / 移除; 拖出时岛不收起. 右下「清空」点两下 (3 s 内) 才清
- 每行的键: `key` (路径) `name` `dir` (~ 开头) `url` `exists` `icon` (字形) `art` (CardIcon 候选: 图片的 file: 地址 | `app:<mime 图标名>` | 字形) `ext` (扩展名大写, 至多 4 个字) `size` (字节, 文件夹与不在的文件 -1)
- 文件被移走或删了: 下次展开时那张卡变灰, 写「已移动」, 不能打开和拖出, 只能移除
- 收起的黑丸默认不显示置物架; 想看件数就把 `shelf` 加进 `compact` (如 `["approval", "voice", "reminder", "media", "progress", "shelf"]`), 有文件时显示「置物架 N 个文件」
- 动作: `add:<text/uri-list>`, `open:` `reveal:` `remove:` 后面每行一个路径 (只认已在置物架上的), `clear`; 置物架空着时没有卡片, `Hub.activate("shelf/files", "add:...")` 照样送到 shelf provider (卡片 id 的 `/` 前就是 provider)

## clip

- 读 KDE Klipper (`org.kde.klipper` `/klipper` `org.kde.klipper.klipper`): `getClipboardHistoryMenu` 新的在前, 取前 `limit` (默认 30) 条文字; 空白, 图片条目 (Klipper 写成「▨ 宽x高 ...」) 和重复的跳过
- 页面 (照岛仔): 一张卡上的列表, 一屏 6 行; 每行 圆点 (固定的是钉子), 一行预览, 复制的时刻 (岛这次启动后第一次见到它的时间; 今天 HH:mm, 昨天, 更早 M/d). 多于 6 条时上面有搜索框 (点进去才收键盘), 按全文开头 600 字过滤. 多行或长的文字有展开箭头: 原样换行显示最多 6 行, 下面写字数和行数
- 每行的键: `key` `text` (一行预览) `full` (开头 600 字, 保留换行, 至多 12 行) `chars` `lines` `pinned` `at` (毫秒, 0 = 没见到过)
- 点一行: `setClipboardContents(全文)`, Klipper 把它放回剪贴板并挪到历史最上面; 行上的时间换成「已复制」1.4 s
- 固定: 存在岛这边 (`$XDG_DATA_HOME/hx-island/clip-pins.json`, 0600, 最多 20 条, 存全文), 排在最前; Klipper 清了历史或没在运行也还在
- 密码: 带 `x-kde-passwordManagerHint: secret` 的复制 (KeePassXC, Bitwarden 等) Klipper 自己就不进历史; 岛在能读到剪贴板时 (QClipboard dataChanged) 再记下它的摘要, 同样的文字不列出
- 「保持展开」(置物架页和剪贴板页右上): 开着时指针离开岛也不收起, 方便拖到别的窗口或对照着复制; 每次展开重置

## aiquota

- 官方 Claude / Codex: 只读本机文件, 不读任何登录令牌, 不请求 Claude / OpenAI 的额度接口 (同岛仔). 不假设只有官方账号: 本机的喜鹊, CC Switch 和 Claude Code / Codex 指向的中转各自是一个来源 (见下面「本机来源」)
- Claude Code: 它只把 5 小时 / 每周额度交给 statusLine 命令的 stdin (`rate_limits.five_hour` / `seven_day`: `used_percentage`, `resets_at` 秒), 不写别的文件; 岛读 statusline 脚本落盘的那份 JSON, `claude_status_files` 里谁有额度用谁, 都有取较新的. 默认 `~/.config/token-tracker/tt-status.json` (机主的 token-tracker 已经在写) 和 `$XDG_STATE_HOME/hx-island/claude-status.json` (自己的 statusline 脚本 `tee` 一份过来即可). 不是官方订阅 (API key, 本地中转) 时 statusline 没有 rate_limits, 页面写明原因
- Codex: `codex_dir/sessions/YYYY/MM/DD/rollout-*.jsonl`, 最新的 8 个文件各读尾部 256 KB, 取最后一个 `event_msg` / `token_count` 里 `rate_limits.primary` / `secondary` 非空的 (`used_percent`, `window_minutes`, `resets_at`); 只认还没过重置时刻的记录; 最新会话走第三方 `model_provider` (如 magpie) 时注明没有官方额度. 文件按 size + mtime 缓存, 没变不重读
- 监视: statusline 文件和它的目录 (常被改名替换), `sessions/`, 最新 rollout 文件和它的日 / 月 / 年目录 (新的一天出新目录); 不监视 `~/.codex` 根 (history.jsonl 一直在写)
- 窗口过了 `resets_at` 就当 0% (已重置), 直到工具再报; 单次定时器挂在最近的重置时刻 (或进入「快重置」的时刻), 不轮询
- 收起的岛 (urgency 1): 某个窗口用到 `alert_pct` (默认 80) % 以上, 或用过一半且 `soon_min` (默认 30) 分钟内重置, 或 DeepSeek 余额不可用; 黑丸写剩下多少「Codex 5 小时剩 14%」(用完写「已用尽」), 环也是剩余, 快用完时为警告色
- 本机来源 (`src/providers/aiquota_local.*`, `local` 默认 true; false 全关). 每个账号 / 中转一张页签, 带来源 (`origin`: 喜鹊 / CC Switch / Claude Code 设置 / Codex 设置), 打码的账号 (`al…r@gmail.com`, 中转写域名), logo 和状态行:
  - 喜鹊 magpie (`magpie_dir`, 默认 `~/.config/magpie`): `gateway.json` 的 `addr` (只认回环地址, 机主的是 `127.0.0.1:3425`) 上 `GET /v1/magpie/quotas` (不带任何 key), 返回 `{data: [{provider, name, icon, plan, user, windows: [{name, used (百分比), limit, resetsAt, aside, balanceText, unit}], balance, error, readError, readAt}]}` — 就是喜鹊自己额度页上它在路由的账号. 有 limit 或 used 的窗口画环 (非 aside 的在前), 只有 balanceText 的窗口 / 账号的 `balance` 是余额; `error` (如登录被拒) 原话放进说明, 不算告警; `readError` 标「喜鹊读取失败 · 显示上次的额度」. 喜鹊没在跑 (连不上) 时读它的缓存 `quotas.json` (`{"<provider>/<user>": {quota: {...}}}`), 标「喜鹊未运行 · 缓存」. 时间是喜鹊的 `Mon 2026-12-28 2:48 AM (UTC+08:00)` 格式. logo: `icon` 为 `file:<名>` 时用 `magpie_dir/icons/<名>`, 为品牌键 (`workbuddy-color`, `kiro`) 时用岛自带的 `assets/ai-icons/<品牌>.png`, 都没有用喜鹊自己的图标 (`image://appicon/magpie`)
  - CC Switch (`ccswitch_db`, 默认 `~/.cc-switch/cc-switch.db`, sqlite 只读打开): `providers` 表里 `is_current = 1` 的 claude / codex 供应商, 名字用机主起的 (`HX-Api-CC`), 地址来自 `settings_config` (claude: `env.ANTHROPIC_BASE_URL` + `ANTHROPIC_AUTH_TOKEN` / `ANTHROPIC_API_KEY`; codex: `config` TOML 里 `model_provider` 那一节的 `base_url` + `auth.OPENAI_API_KEY`). 官方供应商没有 base URL, 不算中转
  - Claude Code `claude_dir/settings.json` 的 `env.ANTHROPIC_BASE_URL`, Codex `codex_dir/config.toml` 的 `model_provider` (不是 `openai` 时) 那一节 `base_url` (key 只取该节 `env_key` 指的环境变量; 绝不拿 `auth.json` 的官方 `OPENAI_API_KEY` 发给中转, 没有 key 就显示「未配置密钥」). 这是 CLI 现在真正走的地方; 指向喜鹊的 (端口同 `gateway.json`) 不另算, 额度就是喜鹊那几张. CLI 走喜鹊或中转时, 没有数字的官方 Claude / Codex 页签不显示
  - 中转的额度: 同主机同 key 只问一次, 用 CLI 本来就发给它的 key, 只发给配置它的那个主机: 先 `GET <根>/api/usage/token` (new-api / one-api: `total_granted` / `total_used` / `total_available`, 500000 = $1, `unlimited_quota`), 不是这个形状再 `GET /v1/dashboard/billing/subscription` + `/v1/dashboard/billing/usage` (OpenAI 式: `hard_limit_usd`, `total_usage` 分). 5xx / 连不上写「中转站无法访问 (HTTP 502)」并保留这次运行里上一次的数字, 404 写「这个中转站没有公开额度接口」. 回环地址的中转 (别的本地网关) 不走代理, 远程的走桌面代理
  - 什么时候问: 启动一次, 展开时 (两次至少隔 60 s), 没有后台定时器; CC Switch 的库, 设置文件和喜鹊缓存都在线程池里读, 不占 GUI 线程; 喜鹊那一问是本机回环, 中转是一次 HTTPS. key 不进日志, 不进卡片, 失败只记状态码
- DeepSeek / OpenAI 兼容余额: 只有配置了 `deepseek_key_file` (文件第一行是 key) 才查, 展开时 `GET deepseek_url` (默认 `https://api.deepseek.com/user/balance`), key 只放在请求头里, 失败只记 HTTP 状态码

## osd

- 系统刚做了什么, 岛上冒一下再收: 只有一张卡 `osd/notice`, 新事件顶掉旧的并重新计时; 收起的岛在它在时显示它 (盖过黑丸原来的活动, 授权与提醒照样优先), 它不进展开页, 不改 PageFocus 的选择. KDE 自己的 OSD 不动 (不抑制, 不替换)
- 每个源的第一次读数是基线, 不出卡; 之后只有真的变了才出: 同一输出的音量或静音变了, 同一屏的亮度百分比变了, 灯的状态变了, 输入法变了
- 音量 / 静音: `pactl subscribe` (PulseAudio 或 pipewire-pulse) 常驻子进程, 只看 `change` on `sink` / `server`; sink 变了跑一次 `pactl --format=json list sinks` (同时只跑一个, 期间再来的合成跑完后再一次), server 变了先 `pactl get-default-sink`. 换了默认输出 (插耳机) 只换基线不出卡. 取最响的声道
- 亮度: `org.kde.ScreenBrightness` 的 `BrightnessChanged(s 屏, i 值, s, s)`; 屏的 `Label` 与 `MaxBrightness` 第一次用到时 GetAll 一次, `BrightnessRangeChanged` 更新上限
- 大写 / 数字锁定: `/dev/input/event*` 里有 Caps / Num 灯的设备 (要在 input 组; 不是就记一行日志, 这一种不出). 打开后立刻 `EVIOCSMASK` 只留 EV_LED 和 EV_SYN, 按键事件根本到不了岛 (没有掩码的内核就不读). KWin 给每个键盘写同一个灯, 按全局状态去重. `/dev/input` 目录变了 (插键盘) 800 ms 后单次重扫
- 输入法: fcitx5 的 `org.fcitx.Fcitx.InputContext1.CurrentIM(s 名字, s 唯一名, s 语言)` 只发给焦点 APP, 所以单独一条会话总线连接 `BecomeMonitor` 只看这一个信号. fcitx 在换焦点时也会报那个窗口自己的输入法: 焦点变化 (KWin 脚本 `SetFrontApps`) 前后 400 ms 内的不出; 所以切换后约 0.4 s 才出卡. 走 Wayland text-input 而不是 D-Bus 的 APP 里切换, 总线上没有这个信号, 看不到
- 电量: UPower DisplayDevice `Percentage` 与 `OnBattery` 常驻为卡片 `battery` (kind battery, progress 0–1, detail.charging; 没有电池就没有这张卡), 只给常驻栏的「电脑电量」(general.show_battery), 不进任何页面也不落到药丸上
- 电源: UPower `OnBattery` 变了出「已接通电源 / 正在使用电池」+ 电量; DisplayDevice `WarningLevel` 从低于 3 升到 3 (低) 及以上且在用电池时出「电量低」(urgency 2, 警告色)
- 蓝牙: BlueZ `Device1.Connected` 变了出「<名字> 已连接 / 已断开」; 连上 4 s 内 `Battery1` 才到的, 把电量补进同一张卡; 连着时电量从 20% 以上掉到以下出「<名字> 电量低」. 启动时已连着的不出
- 关掉某一种: `providers.osd` 里 `volume` `brightness` `locks` `input_method` `power` `bluetooth` 写 false, 那个源根本不启动; `linger_ms` 改停留时长; `pactl` 改 pactl 的路径

## 配置 `~/.config/hx-island/config.json`

文件不存在或读不懂就全用默认值; 每个 provider 节里写了的键覆盖默认值. 岛监视这个文件 (`ConfigWatcher`: 文件和它的目录, 最后一次变化后 200 ms, 内容真的变了且能解析才算): 开关变了的 provider 停掉或启动, 节里有键变了的 provider 用新配置重建, 其他的照常跑, `order` / `compact` / `general` 就地更新.

设置窗口 (`src/ui/settings_controller.cpp`, `qml/settings/`) 每改一个控件就写一次: 重新读文件, 只改那个键, 整个文件用 QSaveFile 原子替换 (0600), 它不认识的键和手写的键都保留. 它写的键: `general.hover_switch` (展开后在页面图标上停约 200 ms 切页, 默认关), `pages.order` (页 key 的数组, 即 island.js `daozaiPages` 的 key; 岛的页序按它排, 没列的和不认识的 key 按岛仔默认顺序排在后面, 空或没写 = 岛仔默认顺序) / `pages.enabled` (`{页 key: bool}`, 没写 = 岛仔默认开关), 两者都实时生效, `providers.<id>.enabled`, `providers.weather.city` + `lat` + `lon` (在用的城市), `cities` (城市列表), `auto_locate`, `units`, `pill`, `providers.aiquota.deepseek_key_file` / `deepseek_url` / `alert_pct` / `soon_min` / `codex_dir` / `claude_dir`. 打开它: 托盘页的「设置…」, 卡片动作 `settings:<分区>`, `hx-island --settings [分区]`; 岛在运行时第二个进程调会话总线上岛自己的 `org.hx.Island1` `/org/hx/Island1/Settings` `org.hx.Island1.Settings.Open(s 分区)` 后退出 (调用失败也不起第二个岛), 窗口只有一个, 关掉就销毁. `order` 决定同 urgency 同 updatedAt 时谁在前, 没列的 provider 排在后面 (展开后的页序)

岛仔 1:1 设置窗口 (#74) 另写这些键, 一次写多个用 `SettingsController::setValues` (一次原子写, null 删键). 目前岛只读 `general.hover_switch`, `pages.order`, `pages.enabled`, `appearance.shape` (`notch` 刘海, 默认, 贴屏幕顶边带外翻的肩; `capsule` 胶囊, 悬在顶边下方, 四角全圆; 实时生效) 和 `providers.*`; 下面其余的键先存着, 岛侧还没读 (窗口里照样显示存下的值):

| 分区 | 键 |
| --- | --- |
| 通用 | `general.autostart` `language` `settings_theme` (system / light / dark, 设置窗口自己的主题) `expand` `expand_speed` `hide_fullscreen` `game_guard` `auto_avoid` `avoid_browsers` `render_compat` `wide_strip` `timezone` `period` `show_clock` `show_seconds` `show_battery` `show_weather` `show_quota` `show_wireless` `show_performance` `resident_date` `resident_order` (常驻项 key 的数组, null = 默认) |
| 外观 / 位置 | `appearance.shape` `size` `minimal`; `position.display` `offset` `panel_mode` `panel_fit` |
| 页面管理 | `pages.order` `pages.enabled` `pages.hidden` (关闭并隐藏的页 key) |
| 音乐 | `music.island_lyrics` `expanded_lyrics` `lyrics_offset` `browser_media` |
| 专注 / 健康 | `providers.agenda.focus_work_min` `focus_break_min` `water_*`; `health.sit_enabled` `sit_min` `nap_quiet` `nap_from` `nap_to` |
| 待办 / 日程 | `tasks.caldav_sync` `caldav_auto`; `calendar.auto_sync`; `providers.agenda.ics` `caldav_url` `meeting_lead_min` |
| 通知 / 邮箱 | `notify.enabled` `system` `show_body` `sound` `glow` `linger_s` `apps.<wechat / wecom / dingtalk / feishu>`; `mail.code_popup` `codes_only` `sync_actions`; `providers.otp.enabled` `otp_hide_s` |
| 天气 | `providers.weather.city` `lat` `lon` `cities` (收藏的城市) `auto_locate` |
| 时光岛 / 性能 / 无线 | `time_island.shortcut`; `performance.page` `bar` `temperature`; `wireless.style` `pick` |

`compact` 决定收起的岛显示什么, 按苹果灵动岛的优先级: 等你授权 > 正在录音 > 提醒正在响 > 正在播放 > 进行中的任务; 不在表里的模板 (proxy, stat: pxy 节点数, webx 在线/总数, hako, top) 只在展开里出现. 空闲 (没有正在发生的) 时岛显示岛仔的常驻栏 (窗口侧 `[island] alwaysShowPill=false` 可隐藏). 想让某个统计也上收起的岛, 把它的模板加进 `compact` (要 urgency >= 1), 详见 contract.md

```json
{
  "general": {"hover_switch": false},
  "pages": {"order": [], "enabled": {}},
  "order": ["voice", "webx", "mpris", "dbus", "hako", "pxy", "top", "net", "agenda", "weather", "notify", "shelf", "clip", "aiquota", "osd"],
  "compact": ["approval", "otp", "voice", "reminder", "media", "progress", "quota", "notify"],
  "providers": {
    "mpris": {"enabled": true},
    "pxy": {"enabled": true, "ports": [19090, 19390], "app": "~/Apps/HX-Pxy.AppImage"},
    "voice": {"enabled": true, "socket": "$XDG_RUNTIME_DIR/wxv-level.island.sock", "linger_ms": 600},
    "webx": {"enabled": true, "url": "http://127.0.0.1:36000", "token_file": "~/.hxwebx/agent-token",
             "poll_ms": 15000, "sound_for_webx": false, "reminders_file": "$XDG_CONFIG_HOME/hx-island/reminders.json"},
    "hako": {"enabled": true, "command": "~/.local/bin/hako", "state_dir": "$XDG_STATE_HOME/hako", "app": "~/Apps/HX-Hako.AppImage"},
    "top": {"enabled": true, "command": "", "min_gap_ms": 10000},
    "dbus": {"enabled": true},
    "agenda": {"enabled": true, "todos_file": "$XDG_CONFIG_HOME/hx-island/todos.json",
               "state_file": "$XDG_STATE_HOME/hx-island/agenda.json", "ics": ["$XDG_CONFIG_HOME/hx-island/calendars"],
               "caldav_url": "", "caldav_credentials_file": "$XDG_CONFIG_HOME/hx-island/caldav-credentials",
               "caldav_min_gap_min": 15, "meeting_lead_min": 5, "focus_work_min": 25, "focus_break_min": 5,
               "water_enabled": false, "water_goal": 8, "water_interval_min": 40, "water_from": "09:00", "water_to": "22:00"},
    "weather": {"enabled": true, "city": "", "cities": [], "auto_locate": false, "units": "celsius", "pill": false, "min_gap_ms": 900000, "rain_threshold": 50, "rain_lead_min": 60,
                "cache_file": "$XDG_CACHE_HOME/hx-island/weather.json"},
    "notify": {"enabled": true, "show_body": false, "otp_hide_s": 60, "ignore": []},
    "shelf": {"enabled": true, "file": "$XDG_DATA_HOME/hx-island/shelf.json"},
    "clip": {"enabled": true, "limit": 30, "pins_file": "$XDG_DATA_HOME/hx-island/clip-pins.json"},
    "aiquota": {"enabled": true, "claude_status_files": ["~/.config/token-tracker/tt-status.json", "$XDG_STATE_HOME/hx-island/claude-status.json"],
                "claude_dir": "~/.claude", "codex_dir": "~/.codex", "alert_pct": 80, "soon_min": 30,
                "deepseek_key_file": "", "deepseek_url": "https://api.deepseek.com/user/balance",
                "local": true, "magpie_dir": "~/.config/magpie", "ccswitch_db": "~/.cc-switch/cc-switch.db"},
    "osd": {"enabled": true, "linger_ms": 1500, "volume": true, "brightness": true, "locks": true,
            "input_method": true, "power": true, "bluetooth": true, "pactl": "pactl"}
  }
}
```

## wireless (BlueZ + UPower, read-only)

Reads the owner's Bluetooth and 2.4G devices over the **system** bus as a plain client: BlueZ `ObjectManager.GetManagedObjects`
plus `InterfacesAdded` / `InterfacesRemoved` and `PropertiesChanged` on `org.bluez.Device1` (Alias, Address, Icon, Class,
Appearance, Paired, Connected) and `org.bluez.Battery1.Percentage`; UPower `EnumerateDevices` / `DeviceAdded` /
`DeviceRemoved` and `PropertiesChanged` for batteries BlueZ does not expose (matched by `NativePath` = the BlueZ path) and
for 2.4G receivers (UPower mouse / keyboard / gamepad … whose `NativePath` is not a BlueZ path). Never pairs, connects or
disconnects. Nearby devices that are neither paired nor connected are not listed.

One card `wireless/devices` (kind `wireless`, value = connected count; no card when there is no device at all) with
`detail.devices`, connected first, then the history (paired, not connected; newest `lastSeen` first):
`{id, name, address, kind, battery (0-100, -1 unknown or not connected), charging (only when UPower knows), connected,
paired, receiver, source ("蓝牙" | "2.4G 接收器"), lastSeen (ms, 0 unknown)}`; `kind` is headset | earbuds | keyboard |
mouse | gamepad | speaker | phone | watch | other. `providers.wireless.state_file`
(default `$XDG_STATE_HOME/hx-island/wireless.json`) keeps when each device was last connected.

## Pages with nothing to show

The island shows a 岛仔 page only when it is on (config.json `pages.enabled`, settings 页面管理) **and** has content:
data of the user's own. `PageRegistry` (src/ui/page_registry.h, a QML context property) computes this live from the
hub's rows; `PageRegistry.visiblePages` (page keys in page order) is the one list the pager, the page dots and the
expanded ring read. A page that loses its content while the island is open leaves the ring and the island moves to
the nearest page still there in the page order (the later one on a tie; PageFocus and ExpandedView). Settings 页面管理
shows a page that is on but has no content greyed, 「暂无数据，有数据时自动显示」. The collapsed resident bar already
draws only items with data (no battery, no weather pill, no quota account, no device: the item is not drawn).

| page | has content when |
|---|---|
| 音乐 music | a media / video card: an MPRIS player is there |
| 专注 focus | the agenda provider's today card (it carries the timer and 专注 N 分钟), or a running focus card |
| 健康 health | water reminders on (agenda detail.water.enabled) or a reminder card |
| 置物架 shelf | a shelf or clipboard card with at least one item (dropping a file still opens the drop target) |
| 待办 tasks | at least one todo today in the agenda card (add one from settings 待办 or `hx-island todo`) |
| 邮箱 mail | a notify / otp card: there are notifications or a code (the inbox card exists only then) |
| AI 额度 quota | a quota card with at least one account |
| 日程 calendar | at least one calendar event today in the agenda card (ICS / CalDAV source) |
| 天气 weather | a weather card with a reading (a city set and data fetched; not the 未设置城市 card) |
| 时光岛 time-island | a timeisland card (no provider yet: hidden) |
| 系统性能 performance | a stat card (HX-Top and the other stat providers); off by default |
| 无线设备 wireless | a wireless / bluetooth card with at least one device |
| HX 应用 hx-apps | at least one of the owner's HX apps runs: a card from pxy, webx (not its reminders), hako, top, `dbus:hxidm`, `dbus:tokei` |

HX 应用 takes 岛仔's 工作台 slot (OFFICE_PAGE 12, first in the default page order) and lists every running HX app as a
工作台 card (`qml/pages/HxAppsPage.qml`): HX-Pxy node · latency, ↑/↓ and the 系统代理 switch; HX-IDM downloads with
progress and speed (全部暂停); HX-Tokei today; HX-Hako last backup (现在备份); HX-webx services; HX-Top CPU, memory and
problem count. Each app's cards feed this page (island.js `hxAppOf` / page_registry.cpp `hxAppOf`), so HX-IDM's
progress card is no longer a 专注 page and its failure card no longer a 健康 reminder; HX-Top's card stays the
系统性能 overview too. Rows use the app's own icon from the icon theme (hx-pxy, hx-idm, hx-tokei, hx-hako,
com.hengxin666.HXTop), falling back to a glyph.

The page a card feeds is `pageOfCard` (C++) / `daozaiIndex` (island.js): the card's own kind first, then its template
or provider; the two tables must stay in step.
