# Changelog

## 0.6.0 — 2027-01-02

### Features
- 各页面常驻: each page stays alive while the island is open; a turn only switches which one shows (#141)
- HX 应用 page 640 wide, the frame follows a wider page (#143)
- 设置: the rest of #119 wired or greyed (#147); HX-UI-Qt modern settings window, every control wired or removed, 置物架 off by default (#155)
- 天气: 岛仔's coloured weather icons 1:1 on the weather page and the resident bar (#148)

### Fixes
- Wheel: todo rows and wireless device pages scroll before the wheel turns a page (#149)
- notify / levels / apps: async bus setup, activation tokens, still audio frames, stale HX app cards (#151)
- 天气: the city in settings is the city the weather uses; never locate when a city is set; IP location removed (#153)
- Resident bar: the AI quota rings keep their delegates; no more `TypeError: Cannot read property 'slot' of null` ×3 when the bell rings or quotas refresh (#159, #158)

### Performance
- The silhouette and its shadow as one pre-tessellated mesh on GPU backends; the frame log times the threads that make the frame (#157)
