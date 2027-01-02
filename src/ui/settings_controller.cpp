// The settings window's model: config.json read and written key by key (settings_controller.h)
#include "ui/settings_controller.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJSValue>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QUrl>

#include "core/config.h"
#include "providers/weather_parse.h"

namespace island {

namespace {

QVariantMap entry(const char *id, const char *title, const char *icon) {
    return {{QStringLiteral("id"), QString::fromLatin1(id)},
            {QStringLiteral("title"), QString::fromUtf8(title)},
            {QStringLiteral("icon"), QString::fromLatin1(icon)}};
}

QVariantMap provider(const char *id, const char *title, const char *text) {
    return {{QStringLiteral("id"), QString::fromLatin1(id)},
            {QStringLiteral("title"), QString::fromUtf8(title)},
            {QStringLiteral("text"), QString::fromUtf8(text)}};
}

QJsonObject effectiveOf(const Config &c, const QJsonObject &raw) {
    // messenger.exclude comes with its default list (the settings window edits it in place); the other messenger.*
    // keys are read as written
    const QJsonValue exclude = Config::valueAt(raw, QStringLiteral("messenger.exclude"));
    return {{QStringLiteral("order"), QJsonArray::fromStringList(c.order)},
            {QStringLiteral("compact"), QJsonArray::fromStringList(c.compact)},
            {QStringLiteral("providers"), c.providers},
            {QStringLiteral("pages"), c.pages},
            {QStringLiteral("general"), c.general},
            {QStringLiteral("messenger"),
             QJsonObject{{QStringLiteral("exclude"),
                          exclude.isArray() ? exclude : QJsonArray::fromStringList(Config::defaultMessengerExclude())}}}};
}

// QML hands a JS array / object over as a QJSValue inside the QVariant, which QJsonValue::fromVariant turns into
// null: that is how the city list was lost ("cities": null, #152). Unwrapped to lists and maps first, all the way down
QVariant plain(const QVariant &v) {
    if (v.metaType() == QMetaType::fromType<QJSValue>())
        return plain(v.value<QJSValue>().toVariant(QJSValue::ConvertJSObjects));
    if (v.metaType().id() == QMetaType::QVariantList) {
        QVariantList out;
        for (const QVariant &e : v.toList())
            out << plain(e);
        return out;
    }
    if (v.metaType().id() == QMetaType::QVariantMap) {
        QVariantMap out;
        const QVariantMap m = v.toMap();
        for (auto it = m.begin(); it != m.end(); ++it)
            out.insert(it.key(), plain(it.value()));
        return out;
    }
    return v;
}

QJsonValue jsonOf(const QVariant &raw) {
    const QVariant v = plain(raw);
    return v.isValid() && !v.isNull() ? QJsonValue::fromVariant(v) : QJsonValue(QJsonValue::Undefined);
}

QString home(const QString &path) {
    const QString h = QDir::homePath();
    return path == h || path.startsWith(h + QLatin1Char('/')) ? QLatin1Char('~') + path.mid(h.size()) : path;
}

} // namespace

QVariantList pageCatalog() {
    return {entry("media", "音乐", "music"),        entry("agenda", "日程", "calendar"),
            entry("notify", "通知", "bell"),        entry("weather", "天气", "cloud-sun"),
            entry("quota", "AI 额度", "gauge"),     entry("shelf", "置物架", "folder"),
            entry("clip", "剪贴板", "clipboard"),   entry("proxy", "代理", "globe"),
            entry("stat", "状态", "activity"),      entry("tray", "托盘", "layout-grid")};
}

QVariantList providerCatalog() {
    return {provider("mpris", "媒体播放", "MPRIS 播放器: 歌曲, 视频, 歌词开关"),
            provider("pxy", "代理", "HX-Pxy 的节点, 系统代理与 TUN 开关"),
            provider("voice", "语音输入", "wxv-ime 按住说话时的音量"),
            provider("webx", "HX-webx", "服务状态与提醒"),
            provider("hako", "备份", "HX-Hako 的上次备份"),
            provider("top", "系统负载", "展开时读一次 CPU, 内存与 hx-top 的问题数"),
            provider("dbus", "D-Bus 卡片", "其他 APP 推到岛上的卡片"),
            provider("net", "网速", "展开时每秒读一次物理网卡的速率"),
            provider("agenda", "日程待办", "待办, 日历, 番茄专注与饮水"),
            provider("weather", "天气", "Open-Meteo 的当前天气与七日预报"),
            provider("notify", "通知", "按应用的未读通知与验证码"),
            provider("shelf", "置物架", "拖到岛上的文件"),
            provider("clip", "剪贴板", "Klipper 的历史与固定"),
            provider("aiquota", "AI 额度", "Claude Code, Codex, DeepSeek, 喜鹊与 CC Switch 的额度"),
            provider("osd", "系统提示", "音量, 亮度, 大小写, 输入法, 电源与蓝牙")};
}

SettingsController::SettingsController(const QString &configPath, QObject *parent)
    : QObject(parent), m_path(configPath) {
    refresh();
}

void SettingsController::setSection(const QString &s) {
    if (s.isEmpty() || s == m_section)
        return;
    m_section = s;
    emit sectionChanged();
}

QString SettingsController::version() const {
#ifdef HX_ISLAND_VERSION
    return QStringLiteral(HX_ISLAND_VERSION);
#else
    return QString();
#endif
}

void SettingsController::refresh() {
    m_raw = Config::readRaw(m_path);
    m_effective = effectiveOf(Config::fromJson(QJsonDocument(m_raw).toJson()), m_raw);
    ++m_revision;
    emit changed();
}

QVariant SettingsController::value(const QString &path) const {
    // the keys Config knows come with their defaults; the rest (general.*, appearance.*, music.*, ...) as written
    const QJsonValue v = Config::valueAt(m_effective, path);
    return (v.isUndefined() ? Config::valueAt(m_raw, path) : v).toVariant();
}

bool SettingsController::write(const std::function<void(QJsonObject &)> &edit) {
    // re-read first: a hand edit made while the window was open is kept
    QJsonObject root = Config::readRaw(m_path);
    edit(root);
    const bool ok = Config::writeRaw(root, m_path);
    m_saveError = ok ? QString() : QStringLiteral("写不进 %1").arg(home(m_path));
    refresh();
    return ok;
}

bool SettingsController::writeValue(const QString &path, const QVariant &value) {
    const QJsonValue v = jsonOf(value);
    return write([&](QJsonObject &root) { Config::setValueAt(root, path, v); });
}

bool SettingsController::setValue(const QString &path, const QVariant &value) {
    const bool ok = writeValue(path, value);
    if (ok && path == QLatin1String("general.autostart")) {
        const QStringList args = autostartArgs(value.toBool());
        if (launch)
            launch(QStringLiteral("systemctl"), args);
        else
            QProcess::startDetached(QStringLiteral("systemctl"), args);
    }
    return ok;
}


bool SettingsController::setValues(const QVariantMap &values) {
    return write([&](QJsonObject &root) {
        for (auto it = values.begin(); it != values.end(); ++it) {
            Config::setValueAt(root, it.key(), jsonOf(it.value()));
        }
    });
}

QVariantMap SettingsController::weatherNow() const {
    const QString configured = value(QStringLiteral("providers.weather.cache_file")).toString();
    QFile f(expandPath(configured.isEmpty() ? QStringLiteral("$XDG_CACHE_HOME/hx-island/weather.json") : configured));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const auto cache = parseWeatherCache(f.readAll());
    if (!cache)
        return {};
    // only the place in use now (#152): the selected city, else the first saved one, else the desktop's location
    // when auto_locate is on; an IP place from before is never shown
    QString city = value(QStringLiteral("providers.weather.city")).toString();
    QVariant lat = value(QStringLiteral("providers.weather.lat")), lon = value(QStringLiteral("providers.weather.lon"));
    const QVariantList cities = value(QStringLiteral("providers.weather.cities")).toList();
    if (city.isEmpty() && !lat.isValid() && !cities.isEmpty()) {
        const QVariantMap c = cities.first().toMap();
        city = c.value(QStringLiteral("name")).toString();
        lat = c.value(QStringLiteral("lat"));
        lon = c.value(QStringLiteral("lon"));
    }
    const bool anyCity = !city.isEmpty() || lat.isValid();
    const WeatherPlace &p = cache->place;
    const bool near = lat.isValid() && lon.isValid() && qAbs(lat.toDouble() - p.lat) < 0.02 && qAbs(lon.toDouble() - p.lon) < 0.02;
    const bool match = p.source == QLatin1String("auto")
                           ? !anyCity && value(QStringLiteral("providers.weather.auto_locate")).toBool()
                           : p.source != QLatin1String("ip") && (near || (!city.isEmpty() && (p.source == city || p.name == city)));
    if (!match)
        return {};
    const auto fc = parseForecast(cache->forecast);
    if (!fc)
        return {};
    QVariantMap m{{QStringLiteral("place"), p.name},          {QStringLiteral("temp"), fc->now.temp},
                  {QStringLiteral("feels"), fc->now.feels},    {QStringLiteral("humidity"), fc->now.humidity},
                  {QStringLiteral("wind"), fc->now.wind},      {QStringLiteral("code"), fc->now.code},
                  {QStringLiteral("day"), fc->now.isDay},      {QStringLiteral("text"), weatherText(fc->now.code)},
                  {QStringLiteral("at"), cache->fetchedAt},    {QStringLiteral("unit"), cache->unit}};
    if (!fc->days.isEmpty()) {
        m.insert(QStringLiteral("high"), fc->days.first().max);
        m.insert(QStringLiteral("low"), fc->days.first().min);
    }
    return m;
}

bool SettingsController::setPages(const QStringList &order, const QVariantMap &enabled) {
    QJsonObject on;
    for (auto it = enabled.begin(); it != enabled.end(); ++it)
        on.insert(it.key(), it.value().toBool());
    return write([&](QJsonObject &root) {
        Config::setValueAt(root, QStringLiteral("pages.order"), QJsonArray::fromStringList(order));
        Config::setValueAt(root, QStringLiteral("pages.enabled"), on);
    });
}

QVariantList SettingsController::pages() const {
    const Config c = Config::fromJson(QJsonDocument(m_raw).toJson());
    const QVariantList all = pageCatalog();
    QVariantList out;
    QStringList seen;
    auto add = [&](const QVariant &v) {
        QVariantMap m = v.toMap();
        const QString id = m.value(QStringLiteral("id")).toString();
        if (seen.contains(id))
            return;
        seen << id;
        m.insert(QStringLiteral("enabled"), c.pageEnabled(id));
        out << m;
    };
    for (const QString &id : c.pageOrder())
        for (const QVariant &v : all)
            if (v.toMap().value(QStringLiteral("id")).toString() == id)
                add(v);
    for (const QVariant &v : all)
        add(v);
    return out;
}

QVariantList SettingsController::providers() const {
    const Config c = Config::fromJson(QJsonDocument(m_raw).toJson());
    QVariantList out;
    for (const QVariant &v : providerCatalog()) {
        QVariantMap m = v.toMap();
        m.insert(QStringLiteral("enabled"), c.enabled(m.value(QStringLiteral("id")).toString()));
        out << m;
    }
    return out;
}

void SettingsController::searchCity(const QString &name) {
    const QString q = name.trimmed();
    if (m_searchReply)
        m_searchReply->abort();
    m_results.clear();
    m_searchError.clear();
    if (q.isEmpty()) {
        emit searchChanged();
        return;
    }
    if (!m_nam) {
        m_nam = new QNetworkAccessManager(this);
        m_nam->setProxy(QNetworkProxy(QNetworkProxy::NoProxy)); // weather / geo requests go DIRECT (#152)
    }
    const QString base = value(QStringLiteral("providers.weather.geocode_url")).toString();
    QNetworkRequest req(geocodeUrl(base.isEmpty() ? QStringLiteral("https://geocoding-api.open-meteo.com/v1/search") : base, q, 8));
    req.setTransferTimeout(10000);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("hx-island"));
    QNetworkReply *reply = m_nam->get(req);
    m_searchReply = reply;
    emit searchChanged();
    connect(reply, &QNetworkReply::finished, this, [this, reply, q] {
        reply->deleteLater();
        if (m_searchReply != reply)
            return; // a newer search replaced it
        m_searchReply = nullptr;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || status != 200) {
            m_searchError = reply->error() == QNetworkReply::OperationCanceledError ? QString()
                                                                                     : QStringLiteral("搜索失败, 检查网络后再试");
        } else {
            for (const GeoMatch &m : parseGeocodeMatches(reply->readAll())) {
                QStringList where;
                if (!m.admin1.isEmpty() && m.admin1 != m.name)
                    where << m.admin1;
                if (!m.country.isEmpty())
                    where << m.country;
                m_results << QVariantMap{{QStringLiteral("name"), m.name},
                                         {QStringLiteral("admin1"), m.admin1},
                                         {QStringLiteral("country"), m.country},
                                         {QStringLiteral("lat"), m.lat},
                                         {QStringLiteral("lon"), m.lon},
                                         {QStringLiteral("label"), where.join(QStringLiteral(" · "))}};
            }
            if (m_results.isEmpty())
                m_searchError = QStringLiteral("没有找到「%1」").arg(q);
        }
        emit searchChanged();
    });
}

bool SettingsController::pickCity(int index) {
    if (index < 0 || index >= m_results.size())
        return false;
    const QVariantMap m = m_results.at(index).toMap();
    // 4 decimals (about 10 m) is all a forecast needs
    const double lat = qRound(m.value(QStringLiteral("lat")).toDouble() * 10000) / 10000.0;
    const double lon = qRound(m.value(QStringLiteral("lon")).toDouble() * 10000) / 10000.0;
    return write([&](QJsonObject &root) {
        Config::setValueAt(root, QStringLiteral("providers.weather.city"), m.value(QStringLiteral("name")).toString());
        Config::setValueAt(root, QStringLiteral("providers.weather.lat"), lat);
        Config::setValueAt(root, QStringLiteral("providers.weather.lon"), lon);
    });
}

bool SettingsController::clearCity() {
    return write([](QJsonObject &root) {
        Config::setValueAt(root, QStringLiteral("providers.weather.city"), QString());
        Config::setValueAt(root, QStringLiteral("providers.weather.lat"), QJsonValue(QJsonValue::Undefined));
        Config::setValueAt(root, QStringLiteral("providers.weather.lon"), QJsonValue(QJsonValue::Undefined));
    });
}

QString SettingsController::pathFromUrl(const QUrl &url) const {
    return home(url.isLocalFile() ? url.toLocalFile() : url.toString());
}

QUrl SettingsController::folderOf(const QString &path) const {
    const QString p = expandPath(path);
    return QUrl::fromLocalFile(p.isEmpty() ? QDir::homePath() : QFileInfo(p).absolutePath());
}

} // namespace island
