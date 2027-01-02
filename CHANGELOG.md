# Changelog

## 0.6.0 — 2027-01-02

### Features
- 各页面常驻: each page stays alive while the island is open; a turn only switches which one shows (#141)
- HX 应用 page 640 wide, the frame follows a wider page (#143)
- 设置: the rest of #119 wired or greyed (#147); HX-UI-Qt modern settings window, every control wired or removed, 置物架 off by default (#155)
- 天气: 岛仔's coloured weather icons 1:1 on the weather page and the resident bar (#148)
- 消息 微信 / QQ: 微信/QQ 多开未读红点、岛边来消息亮起、展开右侧账号栏 — unread red dots on the resident bar, the island's edge lights up (render-thread mesh) when a message arrives, and the account rail beside the open island raises exactly that WeChat / QQ instance; 设置 › 消息与提示 › 微信与 QQ (#162, #164)
- 消息 provider: WeChat / LinuxQQ instances (multi-open, start order), unread from the tray item and notifications, raise per instance; never reads contacts or message bodies (#163, #165)

### Fixes
- Wheel: todo rows and wireless device pages scroll before the wheel turns a page (#149)
- notify / levels / apps: async bus setup, activation tokens, still audio frames, stale HX app cards (#151)
- 天气: the city in settings is the city the weather uses; never locate when a city is set; IP location removed (#153)
- Resident bar: the AI quota rings keep their delegates; no more `TypeError: Cannot read property 'slot' of null` ×3 when the bell rings or quotas refresh (#159, #158)

### Performance
- The silhouette and its shadow as one pre-tessellated mesh on GPU backends; the frame log times the threads that make the frame (#157)
