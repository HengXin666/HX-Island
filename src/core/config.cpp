// Config loading with defaults, path expansion and AppImage lookup
#include "config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>

namespace island {

namespace {

QJsonObject defaultSections() {
    auto on = [](QJsonObject extra = {}) {
        extra.insert(QStringLiteral("enabled"), true);
        return extra;
    };
    return {
        {QStringLiteral("mpris"), on()},
        {QStringLiteral("pxy"), on({{QStringLiteral("ports"), QJsonArray{19090, 19390}},
                                    {QStringLiteral("app"), QStringLiteral("~/Apps/HX-Pxy.AppImage")}})},
        {QStringLiteral("voice"), on({{QStringLiteral("socket"), QStringLiteral("$XDG_RUNTIME_DIR/wxv-level.island.sock")},
                                      {QStringLiteral("linger_ms"), 600}})},
        {QStringLiteral("webx"), on({{QStringLiteral("url"), QStringLiteral("http://127.0.0.1:36000")},
                                     {QStringLiteral("token_file"), QStringLiteral("~/.hxwebx/agent-token")},
                                     {QStringLiteral("poll_ms"), 15000},
                                     {QStringLiteral("sound_for_webx"), false},
                                     {QStringLiteral("reminders_file"), QStringLiteral("$XDG_CONFIG_HOME/hx-island/reminders.json")}})},
        {QStringLiteral("hako"), on({{QStringLiteral("command"), QStringLiteral("~/.local/bin/hako")},
                                     {QStringLiteral("state_dir"), QStringLiteral("$XDG_STATE_HOME/hako")},
                                     {QStringLiteral("app"), QStringLiteral("~/Apps/HX-Hako.AppImage")}})},
        {QStringLiteral("top"), on({{QStringLiteral("command"), QString()}, {QStringLiteral("min_gap_ms"), 10000}})},
        {QStringLiteral("dbus"), on()},
        {QStringLiteral("net"), on()},
        {QStringLiteral("aiquota"),
         on({{QStringLiteral("claude_status_files"),
              QJsonArray{QStringLiteral("~/.config/token-tracker/tt-status.json"),
                         QStringLiteral("$XDG_STATE_HOME/hx-island/claude-status.json")}},
             {QStringLiteral("claude_dir"), QStringLiteral("~/.claude")},
             {QStringLiteral("codex_dir"), QStringLiteral("~/.codex")},
             {QStringLiteral("alert_pct"), 80},
             {QStringLiteral("soon_min"), 30},
             {QStringLiteral("deepseek_key_file"), QString()},
             {QStringLiteral("deepseek_url"), QStringLiteral("https://api.deepseek.com/user/balance")}})},
        {QStringLiteral("agenda"), on({{QStringLiteral("todos_file"), QStringLiteral("$XDG_CONFIG_HOME/hx-island/todos.json")},
                                       {QStringLiteral("state_file"), QStringLiteral("$XDG_STATE_HOME/hx-island/agenda.json")},
                                       {QStringLiteral("ics"), QJsonArray{QStringLiteral("$XDG_CONFIG_HOME/hx-island/calendars")}},
                                       {QStringLiteral("caldav_url"), QString()},
                                       {QStringLiteral("caldav_credentials_file"), QStringLiteral("$XDG_CONFIG_HOME/hx-island/caldav-credentials")},
                                       {QStringLiteral("caldav_min_gap_min"), 15},
                                       {QStringLiteral("meeting_lead_min"), 5},
                                       {QStringLiteral("focus_work_min"), 25},
                                       {QStringLiteral("focus_break_min"), 5},
                                       {QStringLiteral("water_enabled"), false},
                                       {QStringLiteral("water_goal"), 8},
                                       {QStringLiteral("water_interval_min"), 40},
                                       {QStringLiteral("water_from"), QStringLiteral("09:00")},
                                       {QStringLiteral("water_to"), QStringLiteral("22:00")},
                                       {QStringLiteral("sit_enabled"), false},
                                       {QStringLiteral("sit_min"), 60},
                                       {QStringLiteral("nap_quiet"), true},
                                       {QStringLiteral("nap_from"), 12 * 60},
                                       {QStringLiteral("nap_to"), 13 * 60 + 30}})},
        // where (#152): the selected city (city + lat / lon; geocoded by Open-Meteo when only the name is there), else
        // the first of cities ([{name, label, lat, lon}], the settings window's list). Any city: never located. No
        // city: the desktop's location (xdg portal, never the IP) only when auto_locate is on, else no request at
        // all. units: celsius | fahrenheit. pill: icon + temperature beside the clock of the idle pill
        {QStringLiteral("weather"), on({{QStringLiteral("city"), QString()},
                                        {QStringLiteral("cities"), QJsonArray{}},
                                        {QStringLiteral("auto_locate"), false},
                                        {QStringLiteral("units"), QStringLiteral("celsius")},
                                        {QStringLiteral("pill"), false},
                                        {QStringLiteral("min_gap_ms"), 15 * 60 * 1000},
                                        {QStringLiteral("rain_threshold"), 50},
                                        {QStringLiteral("rain_lead_min"), 60},
                                        {QStringLiteral("cache_file"), QStringLiteral("$XDG_CACHE_HOME/hx-island/weather.json")}})},
        // banner: "auto" = drops down from the island only while it owns the server (takeover), else Plasma's popup
        // is the one and the island only lists it (no double popups); true / false force it; banner_s: how long one stays when the app left
        // it to the server; takeover: own org.freedesktop.Notifications when it is free (Plasma's popups off);
        // dnd: banners only for critical ones (history keeps all)
        {QStringLiteral("notify"), on({{QStringLiteral("show_body"), false},
                                       {QStringLiteral("otp"), true},
                                       {QStringLiteral("otp_hide_s"), 60},
                                       {QStringLiteral("banner"), QStringLiteral("auto")},
                                       {QStringLiteral("banner_s"), 4.5},
                                       {QStringLiteral("takeover"), false},
                                       {QStringLiteral("dnd"), false},
                                       {QStringLiteral("ignore"), QJsonArray{}}})},
        {QStringLiteral("shelf"), on({{QStringLiteral("file"), QStringLiteral("$XDG_DATA_HOME/hx-island/shelf.json")}})},
        {QStringLiteral("clip"), on({{QStringLiteral("limit"), 30},
                                     {QStringLiteral("pins_file"), QStringLiteral("$XDG_DATA_HOME/hx-island/clip-pins.json")}})},
        {QStringLiteral("osd"), on({{QStringLiteral("linger_ms"), 1500},
                                    {QStringLiteral("volume"), true},
                                    {QStringLiteral("brightness"), true},
                                    {QStringLiteral("locks"), true},
                                    {QStringLiteral("input_method"), true},
                                    {QStringLiteral("power"), true},
                                    {QStringLiteral("bluetooth"), true},
                                    {QStringLiteral("pactl"), QStringLiteral("pactl")}})},
        // BlueZ + UPower on the system bus, read-only; state_file keeps when each paired device was last connected
        {QStringLiteral("wireless"), on({{QStringLiteral("state_file"), QStringLiteral("$XDG_STATE_HOME/hx-island/wireless.json")}})},
    };
}

} // namespace

bool Config::enabled(const QString &id) const {
    if (!section(id).value(QLatin1String("enabled")).toBool(true))
        return false;
    // a provider that only feeds one page stops with it (设置 › 页面管理): a page that is off costs nothing. 置物架's
    // page owns the shelf (and its drop zone) and the clipboard history
    const QString page = pageOfProvider(id);
    return page.isEmpty() || pageEnabled(page);
}

QString Config::pageOfProvider(const QString &id) {
    if (id == QLatin1String("shelf") || id == QLatin1String("clip"))
        return QStringLiteral("shelf");
    return {};
}

bool Config::pageOnByDefault(const QString &page) {
    // 置物架 is off until turned on (the owner does not use it); 系统性能 as 岛仔 (page_registry.cpp daozaiPages)
    return page != QLatin1String("shelf");
}

QJsonObject Config::section(const QString &id) const { return providers.value(id).toObject(); }

QString Config::string(const QString &id, const QString &key, const QString &fallback) const {
    return section(id).value(key).toString(fallback);
}

int Config::integer(const QString &id, const QString &key, int fallback) const {
    return section(id).value(key).toInt(fallback);
}

bool Config::boolean(const QString &id, const QString &key, bool fallback) const {
    return section(id).value(key).toBool(fallback);
}

int Config::orderOf(const QString &id) const {
    const auto i = order.indexOf(id);
    return i < 0 ? int(order.size()) : int(i);
}

QStringList Config::pageOrder() const {
    QStringList out;
    for (const auto &v : pages.value(QLatin1String("order")).toArray())
        if (v.isString() && !v.toString().isEmpty() && !out.contains(v.toString()))
            out.append(v.toString());
    return out;
}

bool Config::pageEnabled(const QString &id) const {
    const QJsonValue v = pages.value(QLatin1String("enabled")).toObject().value(id);
    return v.isBool() ? v.toBool() : pageOnByDefault(id);
}

bool Config::hoverSwitch() const { return general.value(QLatin1String("hover_switch")).toBool(false); }

QString Config::islandShape() const {
    return appearance.value(QLatin1String("shape")).toString() == QLatin1String("capsule") ? QStringLiteral("capsule")
                                                                                           : QStringLiteral("notch");
}

bool operator==(const Config &a, const Config &b) {
    return a.order == b.order && a.compact == b.compact && a.providers == b.providers && a.pages == b.pages &&
           a.general == b.general && a.appearance == b.appearance && a.position == b.position;
}

QString Config::defaultPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/hx-island/config.json");
}

QStringList Config::defaultMessengerExclude() {
    return {
        // power, battery, brightness
        QStringLiteral("org.kde.powerdevil"), QStringLiteral("powerdevil"), QStringLiteral("Power Management"),
        QStringLiteral("gnome-power-panel"), QStringLiteral("upower"),
        // network, VPN, Bluetooth
        QStringLiteral("org.kde.plasma-nm"), QStringLiteral("networkmanagement"), QStringLiteral("NetworkManager"),
        QStringLiteral("nm-applet"), QStringLiteral("org.kde.bluedevilwizard"), QStringLiteral("bluedevil"),
        // updates, packages
        QStringLiteral("org.kde.discover"), QStringLiteral("org.kde.discover.notifier"), QStringLiteral("discover"),
        QStringLiteral("DiscoverNotifier"), QStringLiteral("packagekitd"), QStringLiteral("PackageKit"),
        QStringLiteral("update-notifier"), QStringLiteral("pamac"), QStringLiteral("pamac-tray"),
        // KDE / Plasma itself: shell, KWin, daemons, devices, screens, screenshots, printing, crash reports, wallet, portal
        QStringLiteral("org.kde.plasmashell"), QStringLiteral("plasmashell"), QStringLiteral("plasma_workspace"),
        QStringLiteral("Plasma Workspace"), QStringLiteral("org.kde.kwin"), QStringLiteral("kwin"),
        QStringLiteral("org.kde.kded6"), QStringLiteral("kded6"), QStringLiteral("kded"), QStringLiteral("ksmserver"),
        QStringLiteral("org.kde.kscreen"), QStringLiteral("kscreen"), QStringLiteral("freespacenotifier"),
        QStringLiteral("org.kde.plasma.devicenotifier"), QStringLiteral("device_notifier"), QStringLiteral("kaccess"),
        QStringLiteral("org.kde.spectacle"), QStringLiteral("spectacle"), QStringLiteral("org.kde.kmix"),
        QStringLiteral("printmanager"), QStringLiteral("org.kde.drkonqi"), QStringLiteral("drkonqi"),
        QStringLiteral("org.kde.kwalletd6"), QStringLiteral("kwalletd6"), QStringLiteral("kwalletd5"),
        QStringLiteral("org.freedesktop.impl.portal.desktop.kde"), QStringLiteral("xdg-desktop-portal-kde"),
        QStringLiteral("org.kde.polkit-kde-authentication-agent-1"),
        // this island
        QStringLiteral("hx-island"), QStringLiteral("HX-Island"),
    };
}

QStringList Config::defaultCompact() {
    // Apple's priority: an approval waiting on the user, the live recording, a reminder firing, what is playing,
    // a running job, then unread notifications; a verification code right after the approval; quota: an AI quota
    // nearly used up or about to reset (aiquota provider, urgency 1). Stats and toggles (pxy nodes, webx 在线/总数,
    // hako, top) are never idle pill content
    return {QStringLiteral("approval"), QStringLiteral("otp"),      QStringLiteral("voice"), QStringLiteral("reminder"),
            QStringLiteral("media"),    QStringLiteral("progress"), QStringLiteral("quota"), QStringLiteral("notify")};
}

Config Config::defaults() {
    Config c;
    // live-activity sources first; order only breaks ties after urgency and updatedAt
    c.order = {QStringLiteral("voice"), QStringLiteral("webx"), QStringLiteral("mpris"), QStringLiteral("dbus"),
               QStringLiteral("hako"), QStringLiteral("pxy"), QStringLiteral("top"), QStringLiteral("net"), QStringLiteral("agenda"),
               QStringLiteral("weather"), QStringLiteral("notify"), QStringLiteral("shelf"), QStringLiteral("clip"),
               QStringLiteral("aiquota"), QStringLiteral("osd"), QStringLiteral("wireless")};
    c.compact = defaultCompact();
    c.providers = defaultSections();
    return c;
}

Config Config::fromJson(const QByteArray &json) {
    Config c = defaults();
    const auto doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return c;
    const auto root = doc.object();
    if (root.value(QLatin1String("order")).isArray()) {
        c.order.clear();
        for (const auto &v : root.value(QLatin1String("order")).toArray())
            c.order.append(v.toString());
    }
    if (root.value(QLatin1String("compact")).isArray()) {
        c.compact.clear();
        for (const auto &v : root.value(QLatin1String("compact")).toArray())
            c.compact.append(v.toString());
    }
    c.pages = root.value(QLatin1String("pages")).toObject();
    c.general = root.value(QLatin1String("general")).toObject();
    c.appearance = root.value(QLatin1String("appearance")).toObject();
    c.position = root.value(QLatin1String("position")).toObject();
    const auto given = root.value(QLatin1String("providers")).toObject();
    for (auto it = given.begin(); it != given.end(); ++it) {
        QJsonObject merged = c.providers.value(it.key()).toObject();
        const auto over = it.value().toObject();
        for (auto o = over.begin(); o != over.end(); ++o)
            merged.insert(o.key(), o.value());
        c.providers.insert(it.key(), merged);
    }
    return c;
}

Config Config::load(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return defaults();
    return fromJson(f.readAll());
}

QJsonObject Config::readRaw(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

bool Config::writeRaw(const QJsonObject &root, const QString &path) {
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

bool Config::migrateWeather(QJsonObject &root) {
    QJsonObject providers = root.value(QLatin1String("providers")).toObject();
    if (!providers.value(QLatin1String("weather")).isObject())
        return false;
    QJsonObject w = providers.value(QLatin1String("weather")).toObject();
    const QJsonObject before = w;
    w.remove(QLatin1String("ip_locate"));
    w.remove(QLatin1String("ip_urls"));
    QJsonArray cities;
    for (const auto &v : w.value(QLatin1String("cities")).toArray())
        if (v.isObject() && !v.toObject().value(QLatin1String("name")).toString().trimmed().isEmpty())
            cities.append(v);
    const QString city = w.value(QLatin1String("city")).toString().trimmed();
    if (!city.isEmpty()) {
        const QJsonValue lat = w.value(QLatin1String("lat")), lon = w.value(QLatin1String("lon"));
        bool listed = false;
        for (const auto &v : cities) {
            const QJsonObject c = v.toObject();
            if (lat.isDouble() && c.value(QLatin1String("lat")).isDouble())
                listed = listed || (qAbs(c.value(QLatin1String("lat")).toDouble() - lat.toDouble()) < 0.001 &&
                                    qAbs(c.value(QLatin1String("lon")).toDouble() - lon.toDouble()) < 0.001);
            else
                listed = listed || c.value(QLatin1String("name")).toString() == city;
        }
        if (!listed) {
            QJsonObject c{{QStringLiteral("name"), city}, {QStringLiteral("label"), QString()}};
            if (lat.isDouble() && lon.isDouble()) {
                c.insert(QStringLiteral("lat"), lat);
                c.insert(QStringLiteral("lon"), lon);
            }
            cities.prepend(c);
        }
    }
    if (w.contains(QLatin1String("cities")) || !cities.isEmpty())
        w.insert(QStringLiteral("cities"), cities);
    if (w == before)
        return false;
    providers.insert(QStringLiteral("weather"), w);
    root.insert(QStringLiteral("providers"), providers);
    return true;
}

void Config::migrateFile(const QString &path) {
    if (!QFile::exists(path))
        return;
    QJsonObject root = readRaw(path);
    if (migrateWeather(root) && writeRaw(root, path))
        qInfo("[config] weather: moved to city / cities / auto_locate (#152)");
}

QJsonValue Config::valueAt(const QJsonObject &root, const QString &dotted) {
    const QStringList keys = dotted.split(QLatin1Char('.'));
    QJsonObject o = root;
    for (qsizetype i = 0; i < keys.size(); ++i) {
        const QJsonValue v = o.value(keys.at(i));
        if (i == keys.size() - 1)
            return v;
        if (!v.isObject())
            return QJsonValue(QJsonValue::Undefined);
        o = v.toObject();
    }
    return QJsonValue(QJsonValue::Undefined);
}

namespace {

void setIn(QJsonObject &o, const QStringList &keys, qsizetype i, const QJsonValue &value) {
    if (i == keys.size() - 1) {
        if (value.isUndefined())
            o.remove(keys.at(i));
        else
            o.insert(keys.at(i), value);
        return;
    }
    QJsonObject child = o.value(keys.at(i)).toObject();
    setIn(child, keys, i + 1, value);
    o.insert(keys.at(i), child);
}

} // namespace

void Config::setValueAt(QJsonObject &root, const QString &dotted, const QJsonValue &value) {
    const QStringList keys = dotted.split(QLatin1Char('.'));
    if (keys.isEmpty() || keys.contains(QString()))
        return;
    setIn(root, keys, 0, value);
}

ConfigWatcher::ConfigWatcher(const Config &current, const QString &path, QObject *parent)
    : QObject(parent), m_path(path), m_current(current), m_fs(new QFileSystemWatcher(this)) {
    QFile f(m_path);
    if (f.open(QIODevice::ReadOnly))
        m_lastBytes = f.readAll();
    m_settle.setSingleShot(true);
    m_settle.setInterval(200);
    connect(&m_settle, &QTimer::timeout, this, &ConfigWatcher::reload);
    connect(m_fs, &QFileSystemWatcher::fileChanged, &m_settle, qOverload<>(&QTimer::start));
    connect(m_fs, &QFileSystemWatcher::directoryChanged, &m_settle, qOverload<>(&QTimer::start));
    arm();
}

void ConfigWatcher::arm() {
    const QString dir = QFileInfo(m_path).absolutePath();
    QDir().mkpath(dir); // so the directory can be watched before the first save
    if (!m_fs->directories().contains(dir))
        m_fs->addPath(dir);
    if (QFile::exists(m_path) && !m_fs->files().contains(m_path))
        m_fs->addPath(m_path);
}

void ConfigWatcher::reload() {
    arm();
    QFile f(m_path);
    const QByteArray bytes = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    if (bytes == m_lastBytes)
        return;
    m_lastBytes = bytes;
    // a half-written file from an editor that does not save atomically: keep the old config until it parses
    if (!bytes.isEmpty() && !QJsonDocument::fromJson(bytes).isObject())
        return;
    Config next = bytes.isEmpty() ? Config::defaults() : Config::fromJson(bytes);
    if (next == m_current)
        return;
    const Config previous = m_current;
    m_current = next;
    emit changed(m_current, previous);
}

QString expandPath(const QString &path) {
    QString p = path;
    if (p == QLatin1String("~") || p.startsWith(QLatin1String("~/")))
        p.replace(0, 1, QDir::homePath());
    const auto env = [](const char *name, const QString &fallback) {
        const QString v = qEnvironmentVariable(name);
        return v.isEmpty() ? fallback : v;
    };
    const QString home = QDir::homePath();
    if (p.contains(QLatin1String("$XDG_RUNTIME_DIR")))
        p.replace(QLatin1String("$XDG_RUNTIME_DIR"),
                  env("XDG_RUNTIME_DIR", QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)));
    p.replace(QLatin1String("$XDG_CONFIG_HOME"), env("XDG_CONFIG_HOME", home + QStringLiteral("/.config")));
    p.replace(QLatin1String("$XDG_STATE_HOME"), env("XDG_STATE_HOME", home + QStringLiteral("/.local/state")));
    p.replace(QLatin1String("$XDG_CACHE_HOME"), env("XDG_CACHE_HOME", home + QStringLiteral("/.cache")));
    p.replace(QLatin1String("$XDG_DATA_HOME"), env("XDG_DATA_HOME", home + QStringLiteral("/.local/share")));
    p.replace(QLatin1String("$HOME"), home);
    return p;
}

QString newestMatch(const QString &dir, const QString &wildcard) {
    const QDir d(expandPath(dir));
    const auto list = d.entryInfoList({wildcard}, QDir::Files, QDir::Time);
    return list.isEmpty() ? QString() : list.first().absoluteFilePath();
}

} // namespace island
