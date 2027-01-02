# 消息: WeChat / QQ instances (`messengers`)

The C++ side of 岛仔's 「通知与消息 — 来消息了，岛边会亮起来。收起时看红点，展开后选账号。」(#54).
`src/providers/messengers_provider.h` is a QML context property `messengers` (null in an `ISLAND_FAKE_HUB` build).

| QML | |
|---|---|
| `messengers.instances` | `[{ id, app: "wechat"\|"qq", index, unread, count, icon }]`: WeChat first, then QQ; `index` is 1-based per app in start order; `count` is the notifications not yet closed, `-1` when only the tray icon says unread, `0` when read; `icon` is `image://appicon/wechat` / `image://appicon/qq` |
| `messengers.anyUnread` | one instance is unread (the collapsed red dot) |
| `messengers.arrived(id, app)` | a message came in: each new notification, and an instance turning unread from its tray icon (the edge light) |
| `messengers.activate(id)` | raise exactly that instance's window; clears its unread |
| `messengers.activated(id, how)` | `sni` / `launch` / `gone` / `refused` / `fake` |
| `messengers.fake` | serving the fixture |
| `messengers.simulateArrival(id)` | fixture only: a message for `id` (UI work, shots) |

## Instances and identity
An instance is a **main process** of WeChat (Linux native 4.x: `/opt/wechat/wechat`, comm `wechat`) or LinuxQQ
(`/opt/QQ/qq`, comm `qq`): the program whose parent is not the same app, and never an Electron `--type=` helper;
`WeChatAppEx`, `crashpad_handler`, QQ音乐 are not instances. Its id is `<app>-<pid>-<starttime>` (岛仔
`Target{pid, started}`): a pid reused by a new process is a new instance, and `activate()` on an id that is gone does
nothing rather than raising another account (岛仔 desktop.rs `three_or_more_instances_never_rebind…`).
A tray item belongs to the instance its owner process (or its nearest ancestor) is; an item whose owner cannot be read
but whose Id/Title says WeChat/微信/QQ is an instance of its own. /proc is read at start, when a tray item comes or
goes, when a messenger notification comes from an unknown pid, and every 15 s (stat of each pid; exe/cmdline only
for comm wechat/qq).

## Unread
- the instance's StatusNotifierItem says `Status` `NeedsAttention` or has an `OverlayIconName`, until the app stops
  saying so after we raised it;
- its icon blinks (two `NewIcon`/`NewAttentionIcon`/`NewOverlayIcon` within 3 s) until it stops for 4 s;
- a notification from it (desktop-entry or app_name wechat/微信/qq; sender pid → instance; an app with one instance
  takes a sender it cannot place, two or more drop it) until the user dismisses it (reason 2), the app closes it
  (reason 3), or `activate()`. Expired ones (reason 1) stay unread.

Notifications are read by a read-only `BecomeMonitor` connection (`NotifyMonitor`); summaries and bodies are never
kept or logged, no Title/ToolTip text is logged, nothing of WeChat's own data is read.

## Raise
`activate(id)`: an xdg-activation token for the island's surface, handed to the item with KDE's
`ProvideXdgActivationToken`, then `Activate(0, 0)` on that instance's item. No item, or `Activate` fails: the
program is started again with the token only when it is the app's only instance (a single-instance app raises its
window); with two or more it refuses rather than raise or start another account. All calls are asynchronous.

## Fixture
`HX_ISLAND_FAKE_MESSENGERS=1`, or `--fixtures DIR` (shots), serves `tests/fixtures/messengers.json` (compiled in as
`:/hx-island/messengers.json`; `DIR/messengers.json` or `HX_ISLAND_FAKE_MESSENGERS_FILE` override): WeChat ① unread
(3), WeChat ② unread (count unknown), QQ ① read.
