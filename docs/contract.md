# 卡片契约 (islandcore 与界面之间)

## Card (C++ struct `island::Card`, QML 里是 ProviderHub 的一行)
| 字段 | 类型 | 说明 |
|---|---|---|
| id | QString | 全局唯一, `<provider>/<本地 id>` |
| provider | QString | 适配器 id: mpris, pxy, voice, webx, hako, top, net, agenda, weather, notify, shelf, clip, aiquota, osd, dbus:<name> |
| kind | QString | 模板: media (音乐), video (视频: 同 media 的页面与收起样式, 胶片图标, 没有氛围光与歌词), toggle, approval, progress, reminder, stat, voice, notify (按应用的未读通知), otp (验证码复制卡), shelf (置物架), clip (剪贴板), quota (AI 额度), osd (系统提示: 收起时盖在黑丸上一会儿, 不进展开页; title 是黑丸上的字, value + progress 是电平条) |
| title / subtitle | QString | 主标题, 副标题 |
| icon | QString | HX-UI-Qt Icon 名或图片地址 (专辑封面: MPRIS 给的 file:// 或 http(s)://), `app:<主题图标>`, `brand:<HxBrands 标记>`; 可用竖线分隔列后备 |
| value | QString | 主数值 (如 "↑1.2 MB/s"), 可空 |
| progress | double | 0..1, -1 表示没有 |
| active | bool | 开关态 / 正在播放 / 正在录音 / 提醒正在响 |
| urgency | int | 0 静默 1 普通 2 需要注意 (岛自动展开) 3 打断 (提醒卡片, 每屏弹出) |
| level | double | 0..1 实时电平 (录音波形), 只在 voice 卡片 |
| actions | list<Action{id,label,icon,style}> | style: primary, danger, plain; id 以 `settings:` 开头 (如 `settings:weather`) 的动作不送 provider, hub 发 `settingsRequested(<分区>)` 打开设置 |
| openApp | QString | 「打开完整 APP」要执行的命令, 可空 |
| app | QString | 卡片属于哪个 APP (desktop entry 或窗口 class, 如 `mpv` `firefox` `hx-hako`), 可空; 它的窗口在前台时卡片不弹出 |
| pid | qint64 | 该 APP 的进程, 0 = 不知道; mpris 取总线名的 GetConnectionUnixProcessID |
| updatedAt | qint64 | ms |
| positionMs / durationMs | qint64 | 只在 media: 播放位置与总长, -1 表示不知道 |
| rate | double | 只在 media: 播放速率, 暂停时为 0 |
| positionAt | qint64 | 只在 media: positionMs 的读取时刻 (epoch ms) |
| input | map | 只在 approval: 卡片要用户输入一段文字 (polkit 密码): `prompt`, `secret` (不回显), `error`, `identity`, `busy`; 空 = 没有输入框 |
| items | list<map> | 只在列表页 (shelf, clip): 页面列出的行, 每行的键见 `providers.md` 对应一节; 动作 id 写成 `动词:参数` |
| requester | map | 只在 approval: 谁在要权限 (HX-ArchGuard 的发起者): `name`, `icon` (file: 图片), `kind` (app / terminal / agent / unit / ssh), `process`, `pid`, `id` (desktop / 包 / 单元 id), `unverified` + `trustNote` (名字可被伪造), `chain` (一行「终端 Konsole › zsh › mkdir」), `nodes` (每节 `label`, `pid`, `cmd`, `cwd`); 只用于显示, provider 已清洗; 空 = 没给, 卡片照旧只看 subtitle |
| detail | map | 某个 provider 自己那一页的数据, 只用于显示; agenda: `day`, `items` (今天的时间线), `water`, `focus` (见 docs/providers.md); weather: `place`, `failed` (上次读失败; 读取时刻是卡片的 updatedAt), `pill`, `now` {`temp`, `feels`, `humidity`, `wind` (km/h), `windDir` (度), `code` (WMO), `icon`, `text`}, `sunrise` / `sunset` (ms), `days` [{`date` (ms), `max`, `min`, `code`, `icon`, `text`, `rain` (降水概率 %)}], `hours` [{`at` (整点 ms), `temp` (没有就不给), `icon`, `rain` (%)}] (回复里的每个小时, 页面只取从当前小时起的 10 个; fixtures 用 `inSec` 代替 `at`), `view` (仅 fixtures: `hours` 时页面先显示逐小时); 没设城市时只有 `unset: true` (页面显示「未设置城市」和卡片的 `settings:weather` 动作); 空 = 没有 |
| items | list | 列表页的行, 只用于显示: notify 是每个应用 `{app, name, icon, unread, rows: [{id, summary, body, at}]}`; shelf, clip 见 docs/providers.md; quota 见下一行; 空 = 没有 |
| items (quota) | list | quota 的 items: 每个 AI 服务一项 (`name`, `plan`, `model` (记录里的模型, 可空), `balance`, `note`, `updatedAt`, `alert`, `alertPct`, `windows`: 每个窗口 `label`, `minutes`, `used` 0..1 或 -1, `resetsAt` epoch ms, `reset`); 空 = 没有 |

media 卡片不逐帧更新位置: 界面自己算 `positionMs + (now - positionAt) * rate`, 只在播放状态, 曲目或 Seeked 变化时收到新行

## Provider (C++ 抽象类 `island::Provider : QObject`)
- `QString id() const`, `QList<Card> cards() const`
- `void activate(const QString &cardId, const QString &actionId)`
- `virtual void answer(const QString &cardId, const QString &text)`: approval 卡片输入框提交的文字, 默认什么都不做
- `virtual void openApp(const QString &cardId)`: 默认把卡片的 openApp 当命令分离启动 (`~` 展开); mpris 先走 MPRIS `Raise`
- `virtual void setExpanded(bool)`: 岛展开 / 收起, 默认什么都不做; 只在展开时读数据的 provider 覆盖它
- signal `cardsChanged()`; 只有 voice 的 level 走单独的 `levelChanged(cardId, double)`, 不重建模型
- 规矩: 空闲时不准有周期定时器; 只靠 D-Bus 信号, SSE, socket, 文件监视, 或到点的单次定时器唤醒; 需要读 CLI 的 (hako, hx-top) 只在岛展开时或收到事件后读一次; 每个 provider 的唤醒源见 `docs/providers.md`

## ProviderHub (QAbstractListModel, QML 单例 `Island.Hub`)
- 行 = 所有 provider 的卡片, 按 urgency 降序, 再按 updatedAt 降序, 再按 config 里 provider 的顺序
- 卡片变化按行增删移改 (`rowsInserted` / `rowsRemoved` / `rowsMoved` / 只带变了的 role 的 `dataChanged`), 从不 `modelReset`; level 只发 `dataChanged(level)`
- roles 与 Card 字段同名, 另有 `cardId` (= id; QML delegate 里 `id` 是保留字, 用 `model.id` 或 `cardId`)
- `Q_INVOKABLE activate(id, action)`, `Q_INVOKABLE answer(id, text)` (approval 的输入框提交, 交给 provider 的 `answer`), `Q_INVOKABLE openApp(id)`, `Q_INVOKABLE get(row) -> map`, `Q_INVOKABLE setExpanded(bool)`
- 属性 `top` (第一行的 map; level 变化不刷新它), `topLevel` (第一行的 level), `count`, `expanded`, `compact` (收起的岛可以显示的模板, 优先级从高到低, 来自 config 的 `compact`)
- 收起的岛只显示「正在发生」的卡片 (界面 `qml/island.js` 的 `liveRank`): 模板在 `compact` 里, 且 approval urgency >= 1 (1 是几秒的通知) / voice 正在录音 / reminder 正在响 (urgency 3 或 active) / media 正在播放 (active) / progress 进行中 (active); 用户另加进 `compact` 的模板 (proxy, stat) 要 urgency >= 1. 先按 `compact` 里的位置, 再按行序; 没有就什么都不显示. 统计卡 (pxy 节点, webx 在线/总数, hako, top) 默认只在展开里. 卡片的 APP 在前台 (`frontApps` 里 pid 相同, 或 app 与窗口的 desktop entry / class 同名, 不分大小写, `org.kde.elisa` 也认 `elisa`) 时不算正在发生, 不弹出: 用户正看着它 (全屏看视频时岛不弹视频卡片). approval, reminder, voice 和 urgency 3 照常弹出
- 属性 `frontApps` (KWin 脚本 `SetFrontApps`): `[{ pid, app, cls }]`, 焦点窗口, 以及焦点屏上最上面且全屏或最大化的窗口
- signal `interrupt(card)`: 一张卡片进入 urgency 3 时发一次, 界面在每块屏弹自绘提醒
- signal `interruptEnded(cardId)`: 这张 urgency 3 卡片离开 (别处已答复, 被取消, 或不再紧急), 界面收起它的提醒; 可选, fixture hub 没有
- 接入: `auto *hub = island::createHub(island::Config::load(), &app); island::registerHubSingleton(hub);` (`src/core/bootstrap.h`, 等于 `qmlRegisterSingletonInstance("Island", 1, 0, "Hub", hub)`)

## D-Bus: org.hx.Island1 (会话总线)
- 岛自己: 服务名 `org.hx.Island1`, 对象 `/org/hx/Island1`, 接口 `org.hx.Island1`; 另有 `/org/hx/Island1/Settings` 接口 `org.hx.Island1.Settings` 的 `Open(s section)` 打开设置窗口 (`hx-island --settings` 用)
  - `Register(s busName, s objectPath)`: 不按前缀命名的 APP 手动登记; objectPath 空时用 `/org/hx/Island1/Provider`; 该名字下线自动移除
  - `Push(s cardJson) -> s cardId`: 一次性卡片, 字段同 Card, 另可带 `ttlMs`; 不带时 urgency < 3 的 10 秒后消失, urgency 3 留到用户点; 没带 actions 时补一个 `dismiss`; id 变成 `dbus:push/<id 或自动编号>`
  - `SetActiveOutput(s name)`, `SetFullscreenOutputs(s names)`, `SetFrontApps(s json)`: 只给岛自己的 KWin 脚本 (`kwin/hx-island`) 用: 焦点窗口所在屏, 最上面窗口是全屏的屏 (岛在那里收起), 前台窗口 `[{"pid":12,"app":"mpv","cls":"mpv"}]`. 脚本只连当前 KWin 有的信号 (KWin 6.8 没有 `workspace.stackingOrderChanged`), 否则顶层抛错整个脚本被卸载
  - `Features() -> as`: 岛在基本契约之外支持什么; 现在是 `["input"]` (approval 卡片的 `input` 与 provider 的 `Answer`); provider 据此决定是否把需要输入的请求交给岛
  - 信号 `Activated(s cardId, s actionId)`: 用户点了 Push 卡片的某个动作, 卡片随即移除
- APP 实现: 服务名 `org.hx.Island1.Provider.<name>`, 对象 `/org/hx/Island1/Provider`, 接口 `org.hx.Island1.Provider`, 方法 `Cards() -> s` (JSON 数组, 字段同 Card, id 是 APP 自己的本地 id), `Activate(s cardId, s actionId)` (收到的是本地 id), 可选 `Answer(s cardId, h text)` (卡片带 `input` 时: 岛把文字写进管道, 关掉写端, 只把读端 fd 随调用传过去, 文字不进总线消息; provider 非阻塞读完), 信号 `Changed()`; 岛按前缀自动发现 (启动时 ListNames, 之后 NameOwnerChanged), 卡片在岛里叫 `dbus:<name>/<本地 id>`, APP 退出自动下岛
- approval urgency 1 = 一条「已经替你处理了」的通知 (例如 ArchGuard 按白名单自动批准后 `Push` 的 `ttlMs` 2500 卡片): 只在收起的岛上显示标题几秒, 不展开, 不抢焦点; urgency >= 2 才是等用户回答的审批
- JSON 缺省: kind `stat`, urgency 1 (超出 0..3 截断), progress -1, level 截到 0..1, 没有 id 的卡片和动作丢弃
