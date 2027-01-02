<p align="center">
  <img src="docs/assets/hero.svg" width="100%" alt="HX-Island: KDE Plasma 6 上的灵动岛, 圆形头像里看板娘踮脚把音乐, 审批, 提醒, 录音几张卡片塞进屏幕顶上的黑岛; 右边三块数: 空闲时 0 个周期定时器, 8 个 provider, 悬停 300 ms 展开">
</p>

<p align="center">
  <a href="https://github.com/HengXin666/HX-Island/actions/workflows/ci.yml"><img alt="ci" src="https://img.shields.io/github/actions/workflow/status/HengXin666/HX-Island/ci.yml?branch=main&style=flat-square&label=ci&labelColor=0a0e15&color=7cc7ff"></a>
  <a href="https://github.com/HengXin666/HX-Island/actions/workflows/appimage.yml"><img alt="appimage" src="https://img.shields.io/github/actions/workflow/status/HengXin666/HX-Island/appimage.yml?branch=main&style=flat-square&label=appimage&labelColor=0a0e15&color=ffb86b"></a>
  <img alt="version 0.5.0" src="https://img.shields.io/badge/version-0.5.0-ff88ff?style=flat-square&labelColor=0a0e15">
  <img alt="KDE Plasma 6 Wayland" src="https://img.shields.io/badge/KDE_Plasma_6-Wayland-1D99F3?style=flat-square&logo=kde&logoColor=white">
  <img alt="Qt 6.8+ QML" src="https://img.shields.io/badge/Qt-6.8%2B_QML-41CD52?style=flat-square&logo=qt&logoColor=white">
  <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white">
  <img alt="idle timers 0" src="https://img.shields.io/badge/空闲定时器-0-7cc7ff?style=flat-square&labelColor=0a0e15">
  <a href="LICENSE"><img alt="license MIT" src="https://img.shields.io/badge/license-MIT-7cc7ff?style=flat-square&labelColor=0a0e15"></a>
</p>

<p align="center"><b>灵动岛: 把自写 APP 的能力收进屏幕顶部一个岛</b><br>
只有正在发生, 跟时间有关的事才出来 · 碰一下顶边就展开 · 在岛上就能批 polkit 授权 · 空闲时不跑任何定时器</p>

<p align="center">
  <img src="docs/assets/shots/full-08-expanded-media.png" width="49%" alt="黑夜主题: 岛在 Plasma 顶栏正中展开成播放器卡片, 封面, 歌名, 进度条和上一首, 暂停, 下一首, 背后一圈封面色的氛围光">
  <img src="docs/assets/shots/full-24-light-expanded-media.png" width="49%" alt="明亮主题: 同一张播放器卡片, 岛依旧是纯黑, 顶栏与桌面换成浅色">
</p>

<p align="center"><a href="#快速开始">快速开始</a> · <a href="#它是怎么工作的">工作原理</a> · <a href="#配置">配置</a> · <a href="#给自己的-app-接上岛">接入</a> · <a href="#路线图">路线图</a></p>

---

屏幕顶部正中, Plasma 面板那一条里, 一块纯黑的岛. 平时看不见; 只有「正在发生、跟时间有关」的事才出来:
等你授权的命令, 正在录音, 到点的提醒, 正在播放的歌, 跑着的任务. 鼠标碰一下屏幕顶边中间就展开成小面板,
看全部卡片 (代理节点, webx 服务, 备份, 系统负载, 托盘图标). 它不是常驻的状态栏, 不显示统计数字.

## 它是怎么工作的

<p align="center"><img src="docs/assets/flow.svg" width="100%" alt="HX-Island 数据流: MPRIS 播放器, hx-pxy 与 HX-webx 与 hako, D-Bus APP 三路卡片进 ProviderHub, 按 urgency 排好再分给收起的黑丸, 展开面板和每屏打断提醒"></p>

1. **provider**: 每个来源是一个 `island::Provider`, 产出 `Card` (`src/providers/`); 空闲时没有任何周期定时器, 只靠 D-Bus 信号, SSE, socket, 文件监视或到点的单次定时器唤醒, 要读 CLI 的 (hako, hx-top) 只在岛展开时读
2. **ProviderHub**: 所有卡片按 urgency 降序, 再按 updatedAt, 再按 config 里的 provider 顺序排成一个列表模型; 变化只按行增删移改, 从不 `modelReset`
3. **收起**: 黑丸只显示「正在发生」的一张: 授权 > 录音 > 提醒 > 播放 > 任务; 卡片所属的 APP 在前台时 (你正看着它, 比如全屏看视频) 不弹出, 审批, 提醒, 录音和 urgency 3 照常
4. **展开与聚焦**: 悬停 300 ms 或点一下展开成 420 宽的面板, 一次一张卡, 顶上一排小图标切页, 最后一页是托盘; 等你授权或提醒到点时直接展开到那一张, 答完才收

| 状态 | 什么时候 | 看起来 |
|---|---|---|
| 空闲 | 没有正在发生的事 | 什么都没有 (透明). 屏幕顶边中间 160x4 px 能接住鼠标, 面板其余照常点 |
| 提示 | 启动后 2.5 s (没有正在发生的事) | 小黑丸: 吉祥物脸 + 「灵动岛」 + 现在几点. 鼠标停在顶边不出提示: 停住 300 ms 直接从空闲一口气长成展开, 中途不停在小黑丸 |
| 收起 | 有正在发生的事 | 黑丸, 说清楚是什么: 脸 (或专辑封面) + 图标和几个字 + 实时部分. 播放: 封面, ♪ 歌名, 真实音量的条; 授权: 脸, 盾牌「需要授权」; 提醒: 脸, 铃铛「该喝水啦～」; 录音: 一个麦克风 + 电平条; 任务: 脸, 标题, 进度环 |
| 展开 | 悬停 300 ms 或点一下 | 420 宽的黑面板, 一次一张卡, 顶上一排小图标切换 (最后一个脸是托盘), Esc 或移开收起 |
| 聚焦 | 等你授权, 或提醒到点 | 展开到那一张卡, 答完才收 |

<details>
<summary><b>设计细节</b>: 页面不自己换, 真实音量条, 在哪块屏, 怎么动起来 (全文见 <code>docs/design.md</code>)</summary>

- **页面不自己换** (`src/ui/page_focus.h`): 展开后显示哪一页只由你决定 (点小图标, 滚轮, 左右滑); 卡片更新, 重新排序, 新卡出现都不换页. 你选过的页下次展开还在; 卡片短暂消失 (播放器切歌时报 Stopped) 3 s 内回来就回到你的页. 小图标一排最右的图钉, 或右键 / 长按小图标, 固定此页
- **音乐条是真实声音** (`src/ui/audio_levels.h`): PipeWire 抓默认输出的 monitor (passive, 不会把休眠的声卡叫醒), 1024 点 FFT 分 5 段, 每秒 30 帧; 只在歌在放且条在屏上时开流, 暂停或收走 0.8 s 后整条流和线程都拆掉. 没有 PipeWire 时不画条, 不拿假动画充数
- **只在当前屏**: 焦点窗口所在的屏. 只有一个岛窗口 (layer-shell Overlay 层), 焦点换屏时整个搬过去; KWin 脚本 `kwin/hx-island` 在焦点变化时调 `org.hx.Island1.SetActiveOutput(屏名)`, 没装脚本时退回到主屏
- **动起来**: 同一块黑色原地长大, 顶边中点不动, 左右对称往外, 往下, 带一点回弹; 收起时内容先淡出, 形状按同一条曲线缩回. 空闲不跑任何动画和定时器

</details>

## 特性

<p align="center"><img src="docs/assets/features.svg" width="100%" alt="HX-Island 六项特性: 有事才出现, 页面不自己换, 真实声音的音乐条, 在岛上审批, 8 个 provider, 托盘也收进来"></p>

## 截图

<p align="center"><img src="docs/assets/states.svg" width="100%" alt="HX-Island 的真实离屏截图: 收起时播放, 录音, 备份进度, 已自动允许四种黑丸; 展开后的播放器, hx-pxy 系统代理, 托盘图标; 聚焦时的 polkit 审批, 岛上输密码, 到点喝水提醒"></p>

<table>
  <tr>
    <td width="50%"><b>视频</b><br><sub>视频卡片用胶片图标, 没有氛围光与歌词; 全屏看视频时岛不弹它</sub></td>
    <td width="50%"><b>今日统计</b><br><sub>HX-Tokei 的今日合计, 顶上一排小图标就是页码</sub></td>
  </tr>
  <tr>
    <td><img src="docs/assets/shots/full-12-expanded-video.png" alt="展开的视频卡片: 葬送的芙莉莲第 12 集, 进度与播放控制"></td>
    <td><img src="docs/assets/shots/full-13-tabs-tokei.png" alt="展开的今日统计卡片: 今日 2 小时 15 分, 分类明细"></td>
  </tr>
  <tr>
    <td><b>审批 (明亮主题)</b><br><sub>HX-ArchGuard 交来的 polkit 请求, 拒绝与允许</sub></td>
    <td><b>托盘菜单</b><br><sub>托盘页里点开一个图标的 dbusmenu</sub></td>
  </tr>
  <tr>
    <td><img src="docs/assets/shots/full-25-light-approval.png" alt="明亮主题下岛上的审批卡片: 允许 systemd-tmpfiles 写入你的用户配置"></td>
    <td><img src="docs/assets/shots/full-21-tray-menu.png" alt="托盘页: 十四个托盘图标, 其中一个展开了配置, 重新启动, 输入法, 退出菜单"></td>
  </tr>
</table>

<sub>截图都是 `fixtures/cards.json` 与 `fixtures/tray.json` 的数据在 `QT_QPA_PLATFORM=offscreen` 下渲染出来的 (`--screenshot-all`), CI 的 island-shots 产物里也有</sub>

## 快速开始

### AppImage

从 GitHub Release 安装或升级 (校验 SHA256SUMS, 留上一版, 新版没在总线上注册 `org.hx.Island1` 就自动回滚, 细节见 [docs/UPGRADE.md](docs/UPGRADE.md)):

```sh
packaging/install-appimage.sh                  # 最新 Release; --tag vX.Y.Z 指定版本, --base <目录 URL> 用别处的产物 (file:// 也行)
packaging/install-appimage.sh rollback         # 回到上一版
packaging/install-appimage.sh status
```

安装脚本可以重复跑, 会放好这些东西 (`APPS_DIR` 可改 `~/Apps`):

| 位置 | 内容 |
|---|---|
| `~/Apps/HX-Island.AppImage` | 软链, 指向 `HX-Island-<版本>-x86_64.AppImage`, 一次 rename 切换; 在跑的岛重启前继续用旧的那份 |
| `~/Apps/.old/` | 换下来的上一版 (留 3 份) 与换版记录 `HX-Island.swap.json` |
| `~/.local/share/hx-island/hx-appimage-install.sh` | 校验过的 HX-UI-Qt 安装脚本, 回滚和 status 用 |
| `~/.local/share/icons/hicolor/256x256/apps/hx-island.png` | 图标, 从 AppImage 里取 (取不到用 `assets/hx-island.png`) |
| `~/.local/share/applications/hx-island.desktop` | `Exec=` 指向软链 |
| `~/.config/systemd/user/hx-island.service` | `ExecStart=` 指向软链, 盖过源码安装的单元; 单元变了才 daemon-reload 与重新启用 |
| `~/.local/share/kwin/scripts/hx-island` | KWin 脚本 (焦点屏与全屏屏), 变了 KWin 只重载这一个脚本 |

### 从源码构建

依赖: Qt 6.8+ (Core Gui Qml Quick QuickControls2), LayerShellQt (没有时岛退成普通窗口), libpipewire-0.3 (没有时不画音乐条), CMake 3.21+, Ninja; 界面组件 HX-UI-Qt 由 CMake 按 tag `v0.21.0` 拉取 (同一 owner 下的 `HX-UI-Qt`, 本地检出用 `-DFETCHCONTENT_SOURCE_DIR_HXUIQT=<目录>`)

```sh
packaging/install.sh            # 用系统 Qt 构建, 装到 ~/.local, 装 KWin 脚本, 启用 systemd 用户单元 hx-island.service
packaging/install.sh /tmp/b     # 指定构建目录; 额外 cmake 参数放 CMAKE_ARGS="..."; 安装前缀 PREFIX (默认 ~/.local)
```

没有 `kpackagetool6` 时 KWin 脚本不装, 实时活动跟着鼠标最后碰过的屏走.

### 待办与日历

```sh
hx-island todo add "写周报" --at 15:00                 # 今天 15:00 (过了就明天); --date 2027-01-04, --daily, --weekly mon,wed,fri
hx-island todo add "每周一三五 20:00 健身"             # 和岛上输入框一样的写法
hx-island todo list                                    # done <id>, rm <id>
hx-island todo import ~/Downloads/work.ics             # 放进 ~/.config/hx-island/calendars/, 岛自己重读
```

岛展开后的「今天」页: 时间线 (待办, 会议, 专注), 番茄专注 (默认 25/5, 收起时黑丸显示进度环), 饮水目标与撤销, 输入框加待办. 会议开始前 5 分钟出卡, 有会议链接时带「加入会议」. 配置见 [docs/providers.md](docs/providers.md#agenda)

### 托盘

```sh
hx-island tray --list                                   # 列出会话里的托盘项 (StatusNotifierItem) 与它们的 Id
hx-island tray --hide-in-plasma [--keep ID,ID] [--dry-run]   # 先备份 Plasma 托盘配置, 再把托盘项都藏起来, 只在岛上出现
hx-island tray --restore-plasma [--dry-run]             # 把备份写回去
```

面板上想留几个常用托盘图标, 装 HX Tray 小部件 (纯 QML, 不用编译; 详见 [plasmoid/README.md](plasmoid/README.md)):

```sh
kpackagetool6 --type Plasma/Applet -i plasmoid/io.github.hengxin666.hxisland.tray   # -u 更新
qdbus6 org.kde.plasmashell /PlasmaShell evaluateScript "$(sed 's/@HIDDEN@//' plasmoid/tools/place.js)"   # 放到每个系统托盘前面
qdbus6 org.kde.plasmashell /PlasmaShell evaluateScript "$(cat plasmoid/tools/check.js)"                   # 只读检查
```

## 配置

两个文件: 卡片从哪来写在 `~/.config/hx-island/config.json` (islandcore), 窗口怎么摆写在 `~/.config/HXLoLi/hx-island.conf` (界面). config.json 改了岛马上用 (变了的 provider 重建), hx-island.conf 只在启动时读

常用的键不用手改: 设置窗口 (托盘页右下的「设置…」, 天气页的「去设置」, 或 `hx-island --settings [general|pages|weather|aiquota|providers|about]`; 岛在运行时只是让它打开窗口, 不会再起一个岛) 有 通用 (悬停切换页面), 页面管理 (开关, 拖动排序), 天气 (搜城市, 按 IP 定位默认关, 单位), AI 额度 (DeepSeek key 文件等), 提供者 (逐个开关), 关于. 天气没设城市时不发任何请求

<details open>
<summary><b><code>~/.config/hx-island/config.json</code></b>: 启用哪些 provider, 顺序, 收起时显示什么</summary>

文件不存在或读不懂就全用默认值; 每个 provider 节里写了的键覆盖默认值. `order` 决定同 urgency 同 updatedAt 时谁在前 (展开后的页序), `compact` 决定收起的岛显示哪些模板, 按优先级从高到低; 不在表里的模板 (proxy, stat) 只在展开里出现. 想让某个统计也上收起的岛, 把它的模板加进 `compact` (要 urgency >= 1)

```json
{
  "order": ["voice", "webx", "mpris", "dbus", "hako", "pxy", "top"],
  "compact": ["approval", "voice", "reminder", "media", "progress"],
  "providers": {
    "mpris": {"enabled": true},
    "pxy": {"enabled": true, "ports": [19090, 19390], "app": "~/Apps/HX-Pxy.AppImage"},
    "voice": {"enabled": true, "socket": "$XDG_RUNTIME_DIR/wxv-level.island.sock", "linger_ms": 600},
    "webx": {"enabled": true, "url": "http://127.0.0.1:36000", "token_file": "~/.hxwebx/agent-token",
             "poll_ms": 15000, "sound_for_webx": false, "reminders_file": "$XDG_CONFIG_HOME/hx-island/reminders.json"},
    "hako": {"enabled": true, "command": "~/.local/bin/hako", "state_dir": "$XDG_STATE_HOME/hako", "app": "~/Apps/HX-Hako.AppImage"},
    "top": {"enabled": true, "command": "", "min_gap_ms": 10000},
    "dbus": {"enabled": true}
  }
}
```

</details>

<details>
<summary><b><code>~/.config/HXLoLi/hx-island.conf</code></b>: 岛摆在哪, 主题, 托盘</summary>

| 键 | 默认 | 说明 |
|---|---|---|
| `[island] placement` | `panel` | `panel`: 黑丸在面板那一条里居中, 只往下长; `below`: 摆在面板下面 |
| `[island] gap` | `6` | `placement=below` 时面板和黑丸之间的像素 |
| `[island] layer` | `overlay` | `overlay` 盖在最大化窗口和面板上; `top` 让全屏窗口盖住它 |
| `[island] exclusiveZone` | `-1` | `placement=below` 时: -1 不理面板的 strut, 0 让合成器把表面推到面板下面 |
| `[island] allScreens` | `false` | 每块屏都有岛 (这时鼠标最后碰过的那块屏也算当前屏) |
| `[island] alwaysShowPill` | `true` | 空闲时显示岛仔的常驻栏 (时钟/电量/天气…); `false` 则空闲时只留顶边细条 |
| `[island] hoverHoldMs` | `300` | 悬停多久展开, 0 只能点开 |
| `[island] pinnedPage` | | 固定的那一页, 由界面里的图钉写入 |
| `[panel] thickness` | `50` | 顶部面板的厚度 |
| `[theme] mode` / `accent` | `dark` / `#ff88ff` | `dark`, `light`, `system`; 强调色 |
| `[render] loop` / `backend` / `releaseAfterMs` / `frameLog` | `basic` / `software` / `30000` / `false` | 渲染循环, 后端, 收起后多久丢掉场景图缓存, 每帧打一行 `[frame]` (同 `HX_ISLAND_FRAMELOG=1`) |
| `[tray] enabled` / `pinned` | `true` / | 在岛的托盘页托管 StatusNotifierItem; `pinned` 是空闲时黑丸里最多 3 个托盘项的 Id (`hx-island tray --list`) |

</details>

<details>
<summary><b>每个 provider 的数据来源与唤醒源</b> (全文见 <code>docs/providers.md</code>)</summary>

| provider | 卡片 | 空闲唤醒 | 只在展开时 |
|---|---|---|---|
| mpris | `mpris/<player>` media | D-Bus PropertiesChanged, Seeked, NameOwnerChanged | - |
| pxy | `pxy/main` toggle | SSE `state` / `groups` 事件, 服务端 15 s 心跳注释行; 守护进程不在时退避重连 (2 s 翻倍到 5 min) | SSE 加 `traffic` 主题 (每秒一条) |
| voice | `voice/recording` voice | level socket 数据报 (只在按住说话时有); 最后一个数据报后 600 ms 单次定时器 | - |
| webx | `webx/services` stat, `webx/reminder/<id>` reminder | 下一个提醒到点的单次定时器; logind PrepareForSleep(false) | 立即读一次, 之后每 15 s 读 `/api/snapshot` (ETag, 多数是 304) 和 `/api/reminders` |
| hako | `hako/backup` stat | `~/.local/state/hako/` 目录与 state.json / history.json 的 inotify (500 ms 合并) | 展开时跑一次 `hako status --json` |
| top | `top/system` stat | 无 | 展开时跑一次 `hx-top --json problems` (两次至少隔 10 s) |
| dbus | `dbus:<name>/<id>`, `dbus:push/<id>` | NameOwnerChanged, 各 APP 的 `Changed`, 方法调用 Register / Push; Push 卡片的 ttl 单次定时器 | - |
| net | `net/total` stat (物理网卡合计 ↑/↓) | 无 | 每秒读一次 `/proc/net/dev`; 收起即停, 卡片也消失 |
| agenda | `agenda/today` 今天的页, `agenda/focus` 专注进度, `agenda/remind/<id>` 到点卡 | 下一个到点的单次定时器; todos.json 与日历文件的 inotify; 专注时进度环步进; 零点一次 | CalDAV (可选, 至少隔 15 min) |

- 提醒: 到点出 urgency 3 的提醒卡片 (done, 10 分钟后再响, 静音); webx 来源的提醒谁来响看它的 `deliver`; webx 读不到时退回本地 `~/.config/hx-island/reminders.json`
- 录音电平: 默认 bind `$XDG_RUNTIME_DIR/wxv-level.island.sock`, 不抢 fcitx5 wxv-addon 自己的 `wxv-level.sock`
- 所有本机请求设 NoProxy, 不走 hx-pxy 自己设的桌面代理

</details>

## 给自己的 APP 接上岛

岛在会话总线上是 `org.hx.Island1` (对象 `/org/hx/Island1`). 两种接法, 字段都同 `Card` ([docs/contract.md](docs/contract.md)):

- **一次性卡片**: `Push(s cardJson) -> s cardId`, 可带 `ttlMs`; 不带时 urgency < 3 的 10 秒后消失, urgency 3 留到用户点; 用户点了动作时岛发信号 `Activated(s cardId, s actionId)`
- **常驻 provider**: 服务名 `org.hx.Island1.Provider.<name>`, 对象 `/org/hx/Island1/Provider`, 实现 `Cards() -> s` (JSON 数组), `Activate(s cardId, s actionId)`, 可选 `Answer(s cardId, h text)`, 信号 `Changed()`; 岛按前缀自动发现, APP 退出自动下岛. 不按前缀命名的用 `Register(s busName, s objectPath)` 手动登记
- `Features() -> as` 现在是 `["input"]`: approval 卡片可以带输入框 (polkit 密码), 文字写进管道, 只把读端 fd 随 `Answer` 传过去, 不进总线消息

```sh
busctl --user call org.hx.Island1 /org/hx/Island1 org.hx.Island1 Push s \
  '{"id":"build","kind":"progress","title":"编译中","progress":0.4,"urgency":1,"active":true,"ttlMs":5000}'
```

| 卡片字段 | 说明 |
|---|---|
| `kind` | 模板: media (音乐), video, toggle, approval, progress, reminder, stat, voice |
| `urgency` | 0 静默 1 普通 2 需要注意 (岛自动展开) 3 打断 (每屏弹出) |
| `progress` / `level` | 0..1, -1 表示没有; `level` 只在 voice |
| `actions` | `[{id, label, icon, style}]`, style: primary, danger, plain |
| `app` / `pid` | 卡片属于哪个 APP; 它的窗口在前台时卡片不弹出 |

## 项目进展

<p align="center"><img src="https://raw.githubusercontent.com/HengXin666/HX-Island/readme-stats/stats.svg" width="100%" alt="HX-Island 进展卡: 提交数, 合入的 PR, 净增代码行, 活跃天数, 净代码行折线与每日提交柱, 右下角看板娘举杯喝水"></p>

<sub>由 `.github/workflows/readme-stats.yml` 在每次合入和每周一从 git 历史重画, 发到孤儿分支 `readme-stats`, 不往 main 加提交</sub>

## 路线图

- [x] 灵动岛基本版 (#2), 仿 iPhone 造型, 托盘宿主与审批卡 (#3)
- [x] 岛进面板居中, 只在焦点屏, 吉祥物图标 (#4, #5)
- [x] AppImage 打包 (#8)
- [x] 一段展开, 收起后释放内存 (#11)
- [x] HX Tray 面板小部件, 常用托盘项上面板 (#14, #16)
- [x] 页面只由你的手换, 音乐条来自真实 PipeWire 电平 (#17, #19)
- [x] 封面取色的氛围光, 平滑的歌声与人声电平 (#21)
- [x] 在岛上批 polkit 并输入密码 (#23)
- [x] 灯光跟着声音, 全屏时让开, 音乐与视频分开 (#25)
- [x] urgency 3 卡片离开时收起提醒 (#27)
- [ ] 还没有排期, 欢迎开 issue

## 开发

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DFETCHCONTENT_SOURCE_DIR_HXUIQT=<HX-UI-Qt 检出>
cmake --build build
build/hx-island --version
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure        # islandcore 单元测试与离屏截图
QT_QPA_PLATFORM=offscreen build/hx-island --fixtures fixtures --report-memory 3   # 用 fixtures 跑 3 秒后报 VmRSS
QT_QPA_PLATFORM=offscreen build/hx-island --fixtures fixtures --screenshot-dir /tmp/shots --screenshot-all
qmltestrunner -input plasmoid/tests                                         # HX Tray 的排序
plasmoid/tools/shell.sh /tmp/shots                                          # 隐藏的 Xvfb 上起真 plasmashell 截图; THEME=dark
```

`hx-island` 的其他选项: `--scene NAME` 选 fixtures 里的一幕, `--theme dark|light|system`, `--no-layer-shell` (Wayland 下也用普通窗口)

| 目录 | 内容 |
|---|---|
| `src/core` | islandcore: Card, Provider, ProviderHub, 配置, SSE 解析, 托盘宿主 |
| `src/providers` | mpris, pxy, voice, webx (含提醒排程), hako, top, dbus, net |
| `src/ui` | 窗口侧: layer-shell, 换屏, 页面焦点, PipeWire 音量条, 氛围光, 截图 |
| `qml` | 岛的形状, 收起与展开, 各模板的页面 |
| `kwin/hx-island` | KWin 脚本: 焦点屏, 全屏屏, 前台窗口 |
| `plasmoid` | HX Tray 面板小部件, 测试与在 Xvfb 上截图的工具 |
| `packaging` | AppImage, 源码安装, systemd 用户单元, desktop 文件 |
| `fixtures` | 截图与测试用的卡片和托盘数据 |
| `docs` | [design.md](docs/design.md) 设计, [contract.md](docs/contract.md) 卡片契约与 D-Bus, [providers.md](docs/providers.md) 每个 provider |

## 参与贡献

- 先开 issue 说清要解决什么, 一个 PR 对应一个 issue, 分支从 `main` 开
- 改 provider 守住契约: 空闲时不准有周期定时器, 唤醒源写进 `docs/providers.md`; 卡片字段变了同步 `docs/contract.md`
- 提交前 `ctest` 全过; 界面改动附 `--screenshot-all` 的截图
- PR 正文写 `## Why` 与 `Closes #N`, CI (ci, plasmoid) 绿后 squash 合入
- README 的卡片 (`docs/assets/*.svg`) 由 `docs/assets/showcase.json` 生成, 不手改 SVG: 改 json 后按 HX-Home skill `hx-readme-showcase` 跑 `showcase.py`, 截图墙跑 `python3 docs/assets/signature.py docs/assets/showcase.json --skill <skill 目录>`

## 许可

[MIT](LICENSE)

---

<p align="center">
  <img src="docs/assets/art/sticker.png" width="96" alt="看板娘举起一杯水, 旁边的小铃铛在响">
  <br><sub>到点了, 看板娘举杯提醒你喝水 (岛上那张「该喝水啦～」就是她)</sub>
</p>
