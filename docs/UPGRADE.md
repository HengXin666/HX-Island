# 升级

按 HX-Home `wiki/shared/upgrade-contract.md` 写; `python3 scripts/upgrade.py check HX-Island` (在 HX-Home) 核对

## 产物

- `HX-Island-<版本>-x86_64.AppImage`, 由 `.github/workflows/appimage.yml` 在 `v<版本>` tag 上打包并发 Release; 同一个 Release 带 `hx-appimage-install.sh` (HX-UI-Qt `packaging/`, 随 `CMakeLists.txt` 钉的 tag) 和覆盖这两个文件的 `SHA256SUMS`
- 源码安装 `packaging/install.sh` 用本机系统 Qt 编译, 是 HX-Home 安全红线第 5 条写明的例外 (文件里有 `hx-upgrade: allow local-build-in-install`), 不留上一版也不回滚, 只给开发用

## 安装位置

- `packaging/install-appimage.sh` 从 Release 下载 `hx-appimage-install.sh`, 按 `SHA256SUMS` 校验后交给它换版:
  - 新版下载到 `~/Apps/HX-Island-<版本>-x86_64.AppImage` 并校验, `~/Apps/HX-Island.AppImage` 软链用一次 rename 切过去; 任何一步失败旧版原样
  - 上一版移到 `~/Apps/.old/` (留最新 3 份), 换版记录 `~/Apps/.old/HX-Island.swap.json`
  - 之前装的是一个普通文件 (旧版脚本装的) 时, 它作为 `HX-Island-legacy-<时间>.AppImage` 进 `.old/`
- systemd 用户单元 `~/.config/systemd/user/hx-island.service` 的 `ExecStart=` 指向软链, 换版前写好; 校验过的安装脚本留一份在 `~/.local/share/hx-island/hx-appimage-install.sh`, 回滚和 `status` 不用联网
- 在跑的岛一直开着自己那份文件, 直到单元重启

## 状态与版本

每个文件都是 `{"version": N, ...}`, 经 `src/core/state_json.cpp` 用 HX-UI-Qt 的 `StateFile` 读写: 版本比本版新的文件照常显示但不写 (保存时留一份 `<文件>.v<N>.bak`); 读不了的文件先改名 `<文件>.corrupt-<时间>` 再从空开始; 没有 `version` 的旧文件在第一次改写前留 `<文件>.pre-v1` (最多 3 份 `.pre-v*`); 本版不认识的顶层键原样写回, 降级再升级不丢

| 文件 | 内容 | 版本 |
|---|---|---|
| `$XDG_CONFIG_HOME/hx-island/todos.json` | 待办 (岛和 `hx-island todo` 共用) | 1 (`agenda::kTodosVersion`) |
| `$XDG_STATE_HOME/hx-island/agenda.json` | 番茄钟和今天的喝水 | 1 |
| `$XDG_DATA_HOME/hx-island/clip-pins.json` | 剪贴板置顶 | 1 (`kPinsVersion`) |
| `$XDG_DATA_HOME/hx-island/shelf.json` | 搁物架上的文件引用 | 1 (`kShelfVersion`) |
| `$XDG_CONFIG_HOME/hx-island/reminders.json` | webx 不在时的本地提醒 | 1 |

- 派生数据不迁移: 天气缓存带 `version`, 不同就丢掉重取; CalDAV 缓存 `caldav-cache.ics` 每次同步重写
- 只有顶层键会原样保留; 以后给数组里的条目加字段, 要么放进新的顶层键, 要么升版本号 (旧版遇到就只读)
- 新版文件只读时, 岛和 `hx-island todo` 在日志 / stderr 里说明, 界面上还没有提示

## 回滚

- 自动: `install-appimage.sh` 用 `--unit hx-island.service --wait-confirm` 换版, 重启单元后等新版自己确认; 新版在 `main` 里先 `guardStartup()`, 拿到会话总线上的 `org.hx.Island1` 后 `confirmSwap()`. 60 秒 (`--timeout`) 内没确认, 或单元进了 failed, 就把上一版放回原处, 记下这个版本不再装, 再重启单元
- 新版没确认就被启动超过 2 次 (比如登录时由单元拉起) 时, 它自己在 `guardStartup()` 里换回上一版并退出, 单元的 `Restart=on-failure` 拉起上一版
- 手动: `packaging/install-appimage.sh rollback`; 看现状: `packaging/install-appimage.sh status`
- 被回滚的版本要再装: `packaging/install-appimage.sh --tag v<版本> --force`

## 会话

换版就是重启 `hx-island.service`, 岛消失几秒再出现. 会断的:

- 通知收件箱和还没点掉的提醒卡片只在内存里, 重启后清空
- 正在展开的岛和正在播放的动画回到收起状态
- ArchGuard 等审批: 岛不在时 300 ms 后退回它自己的窗口 (HX-Home `wiki/shared/island-approval.md`), 审批不丢
- 待办, 番茄钟, 喝水, 置顶, 搁物架都在上面的文件里, 重启后接着用; 剪贴板历史在 Klipper, 媒体与网速从源头重读

不排空: 岛上没有下载或输入这类做到一半的事, 重启不等
