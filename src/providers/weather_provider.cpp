// weather provider: reads on expand only (min gap, exponential back-off after failures), one forecast request per
// read plus a location lookup when the place is not known yet; nothing runs while idle except the one rain timer
#include "weather_provider.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSaveFile>

namespace island {

namespace {

const QString kNowId = QStringLiteral("weather/now");
const QString kRainId = QStringLiteral("weather/rain");
constexpr qint64 kHour = 3600 * 1000;
constexpr qint64 kIpPlaceTtl = 6 * kHour; // an IP location is looked up again after this
constexpr qint64 kRainFromCache = 3 * kHour; // a cache older than this at start arms no rain card
constexpr qint64 kRainHorizon = 12 * kHour;
constexpr qint64 kMaxBackoff = 2 * kHour;

QString hhmm(qint64 ms) { return QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("HH:mm")); }

QString degrees(double v) { return QString::number(qRound(v)) + QStringLiteral("°"); }

QString fall(int code) { return code >= 71 && code <= 86 ? QStringLiteral("雪") : QStringLiteral("雨"); }

} // namespace

WeatherProvider::WeatherProvider(const Config &cfg, QObject *parent) : Provider(parent) {
    const QJsonObject sec = cfg.section(id());
    m_city = cfg.string(id(), QStringLiteral("city")).trimmed();
    const QJsonValue lat = sec.value(QLatin1String("lat")), lon = sec.value(QLatin1String("lon"));
    const bool coords = lat.isDouble() && lon.isDouble() && qAbs(lat.toDouble()) <= 90 && qAbs(lon.toDouble()) <= 180 &&
                        !(lat.toDouble() == 0 && lon.toDouble() == 0);
    if (coords) {
        m_where = Where::Coords;
        m_lat = lat.toDouble();
        m_lon = lon.toDouble();
    } else if (!m_city.isEmpty()) {
        m_where = Where::City;
    } else if (cfg.boolean(id(), QStringLiteral("ip_locate"), false)) {
        // opt-in only: behind a proxy or TUN the IP is the exit's, so this finds the exit's city (#69)
        m_where = Where::Ip;
    }
    m_fahrenheit = cfg.string(id(), QStringLiteral("units")) == QLatin1String("fahrenheit");
    m_pill = cfg.boolean(id(), QStringLiteral("pill"), false);
    m_cacheFile = expandPath(cfg.string(id(), QStringLiteral("cache_file"), QStringLiteral("$XDG_CACHE_HOME/hx-island/weather.json")));
    m_forecastUrl = cfg.string(id(), QStringLiteral("forecast_url"), QStringLiteral("https://api.open-meteo.com/v1/forecast"));
    m_geocodeUrl = cfg.string(id(), QStringLiteral("geocode_url"), QStringLiteral("https://geocoding-api.open-meteo.com/v1/search"));
    for (const auto &v : cfg.section(id()).value(QLatin1String("ip_urls")).toArray())
        m_ipUrls << v.toString();
    if (m_ipUrls.isEmpty())
        m_ipUrls = {QStringLiteral("https://ipwho.is/"), QStringLiteral("https://free.freeipapi.com/api/v1/json")};
    m_minGapMs = qMax(0, cfg.integer(id(), QStringLiteral("min_gap_ms"), m_minGapMs));
    m_rainThreshold = qBound(1, cfg.integer(id(), QStringLiteral("rain_threshold"), m_rainThreshold), 100);
    m_rainLeadMs = qint64(qMax(0, cfg.integer(id(), QStringLiteral("rain_lead_min"), 60))) * 60 * 1000;

    // the normal network path: the desktop proxy / TUN applies as for any app (Open-Meteo is not on loopback)
    m_nam = new QNetworkAccessManager(this);
    m_rainTimer.setSingleShot(true);
    m_rainTimer.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_rainTimer, &QTimer::timeout, this, &WeatherProvider::onRainTimer);
    loadCache();
}

QString WeatherProvider::placeKey() const {
    switch (m_where) {
    case Where::Coords:
        return QString::number(m_lat, 'f', 4) + QLatin1Char(',') + QString::number(m_lon, 'f', 4);
    case Where::City:
        return m_city;
    case Where::Ip:
        return QStringLiteral("ip");
    case Where::Unset:
        break;
    }
    return {};
}

void WeatherProvider::setExpanded(bool expanded) {
    // no place: nothing is sent, not even a lookup (the card asks the user to set a city)
    if (expanded && m_where != Where::Unset && m_phase == Phase::Idle && nowMs() >= m_nextAllowed)
        start();
}

void WeatherProvider::start() {
    m_phase = Phase::Locating;
    if (m_where == Where::Coords) {
        if (!m_place || m_place->source != placeKey())
            m_place = WeatherPlace{m_city, m_lat, m_lon, placeKey(), nowMs()};
        return fetchForecast();
    }
    if (m_where == Where::City) {
        if (m_place && m_place->source == m_city)
            return fetchForecast();
        get(geocodeUrl(m_geocodeUrl, m_city), [this](bool ok, const QByteArray &body) {
            auto p = ok ? parseGeocode(body, m_city) : std::nullopt;
            if (!p) {
                qWarning("[weather] cannot find the city %s", qPrintable(m_city));
                return finish(false);
            }
            p->resolvedAt = nowMs();
            m_place = p;
            fetchForecast();
        });
        return;
    }
    if (m_place && m_place->source == QLatin1String("ip") && nowMs() - m_place->resolvedAt < kIpPlaceTtl)
        return fetchForecast();
    locate(m_ipUrls);
}

void WeatherProvider::locate(const QStringList &urls) {
    if (urls.isEmpty()) {
        // every lookup failed: the last IP place still beats nothing
        if (m_place && m_place->source == QLatin1String("ip"))
            return fetchForecast();
        qWarning("[weather] cannot locate by IP");
        return finish(false);
    }
    get(QUrl(urls.first()), [this, rest = urls.mid(1)](bool ok, const QByteArray &body) {
        auto p = ok ? parseIpLocation(body) : std::nullopt;
        if (!p)
            return locate(rest);
        p->resolvedAt = nowMs();
        m_place = p;
        fetchForecast();
    });
}

void WeatherProvider::fetchForecast() {
    m_phase = Phase::Fetching;
    get(forecastUrl(m_forecastUrl, *m_place, m_fahrenheit), [this](bool ok, const QByteArray &body) {
        QString why;
        auto f = parseForecast(body, &why);
        if (!f) {
            qWarning("[weather] forecast: %s", qPrintable(ok ? why : why.isEmpty() ? QStringLiteral("no reply") : why));
            return finish(false);
        }
        m_forecast = std::move(f);
        m_fetchedAt = nowMs();
        saveCache(body);
        finish(true);
    });
}

void WeatherProvider::finish(bool ok) {
    m_phase = Phase::Idle;
    const qint64 now = nowMs();
    m_failed = !ok;
    if (ok) {
        m_failures = 0;
        m_nextAllowed = now + m_minGapMs;
        armRain(now);
    } else {
        // the gap doubles per failure in a row: 15, 30, 60 min, then every 2 h
        const int n = qMin(++m_failures, 8);
        m_nextAllowed = now + qMin(kMaxBackoff, qMax<qint64>(m_minGapMs, 1000) << (n - 1));
    }
    emit cardsChanged();
    emit fetchFinished(ok);
}

void WeatherProvider::get(const QUrl &url, std::function<void(bool, const QByteArray &)> done) {
    QNetworkRequest req(url);
    req.setTransferTimeout(10000);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("hx-island"));
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        done(reply->error() == QNetworkReply::NoError && status == 200, reply->readAll());
    });
}

void WeatherProvider::loadCache() {
    if (m_where == Where::Unset)
        return; // an old cache (an IP place from before #69) is not shown: the card asks for a city instead
    QFile f(m_cacheFile);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const auto c = parseWeatherCache(f.readAll());
    if (!c)
        return;
    m_place = c->place;
    m_forecast = parseForecast(c->forecast);
    m_fetchedAt = c->fetchedAt;
    const bool samePlace = c->place.source == placeKey() && c->unit == (m_fahrenheit ? QStringLiteral("fahrenheit")
                                                                                      : QStringLiteral("celsius"));
    // a cache for another place (the city changed) is shown until the first read, which may start at once
    m_nextAllowed = samePlace ? m_fetchedAt + m_minGapMs : 0;
    const qint64 now = nowMs();
    if (samePlace && now - m_fetchedAt < kRainFromCache)
        armRain(now);
}

void WeatherProvider::saveCache(const QByteArray &body) const {
    QDir().mkpath(QFileInfo(m_cacheFile).absolutePath());
    QSaveFile f(m_cacheFile);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(weatherCacheJson({*m_place, body, m_fetchedAt,
                              m_fahrenheit ? QStringLiteral("fahrenheit") : QStringLiteral("celsius")}));
    f.commit();
}

void WeatherProvider::armRain(qint64 now) {
    m_rainTimer.stop();
    m_rainDue = 0;
    const auto spell = m_forecast ? nextRain(*m_forecast, now, m_rainThreshold, kRainHorizon) : std::nullopt;
    if (!spell || spell->startsAt == m_rainDismissed) {
        m_rain.reset(); // the new forecast has no rain coming (or the user already said 知道了 to this one)
        return;
    }
    const bool wasShown = m_rain && m_rain->shown && m_rain->spell.startsAt == spell->startsAt;
    const qint64 due = spell->startsAt - m_rainLeadMs;
    m_rain = RainAlert{*spell, wasShown || due <= now};
    m_rainDue = m_rain->shown ? spell->startsAt + kHour : due;
    m_rainTimer.start(int(qBound<qint64>(0, m_rainDue - now, kRainHorizon + kHour)));
}

void WeatherProvider::onRainTimer() {
    if (m_rain && !m_rain->shown) {
        m_rain->shown = true;
        m_rainDue = m_rain->spell.startsAt + kHour;
        m_rainTimer.start(int(qMax<qint64>(0, m_rainDue - nowMs())));
    } else {
        m_rain.reset(); // the rain started an hour ago: the card has said what it had to
        m_rainDue = 0;
    }
    emit cardsChanged();
}

void WeatherProvider::activate(const QString &cardId, const QString &actionId) {
    if (cardId != kRainId || actionId != QLatin1String("dismiss") || !m_rain)
        return;
    m_rainDismissed = m_rain->spell.startsAt;
    m_rain.reset();
    m_rainTimer.stop();
    m_rainDue = 0;
    emit cardsChanged();
}

QList<Card> WeatherProvider::cards() const {
    QList<Card> out;
    if (m_where == Where::Unset) {
        Card c;
        c.id = kNowId;
        c.provider = id();
        c.kind = QStringLiteral("weather");
        c.title = QStringLiteral("天气");
        c.subtitle = QStringLiteral("未设置城市");
        c.icon = QStringLiteral("map-pin");
        c.urgency = 0;
        c.detail = {{QStringLiteral("unset"), true}};
        c.actions = {Action{QStringLiteral("settings:weather"), QStringLiteral("去设置"), QStringLiteral("map-pin"),
                            QStringLiteral("primary")}};
        out << c;
        return out;
    }
    if (m_forecast && m_place) {
        const WeatherNow &n = m_forecast->now;
        Card c;
        c.id = kNowId;
        c.provider = id();
        c.kind = QStringLiteral("weather");
        c.title = m_place->name.isEmpty() ? QStringLiteral("天气") : m_place->name;
        c.subtitle = QStringLiteral("%1 · 体感 %2 · 湿度 %3%").arg(weatherText(n.code), degrees(n.feels)).arg(n.humidity);
        c.value = degrees(n.temp);
        c.icon = weatherIcon(n.code, n.isDay);
        c.urgency = 0;
        c.updatedAt = m_fetchedAt; // when it was read: the page says so (stale cache, failed read)
        c.detail = weatherDetail(*m_forecast, *m_place, m_failed, m_pill);
        out << c;
    }
    if (m_rain && m_rain->shown) {
        const RainSpell &s = m_rain->spell;
        Card r;
        r.id = kRainId;
        r.provider = id();
        r.kind = QStringLiteral("reminder");
        r.value = QStringLiteral("天气");
        // the time it starts, not "in N minutes": the card is built once and would go stale
        r.title = s.startsAt - nowMs() <= 10 * 60 * 1000 ? QStringLiteral("马上要下%1了").arg(fall(s.code))
                                                        : QStringLiteral("%1 前后有%2").arg(hhmm(s.startsAt), fall(s.code));
        r.subtitle = QStringLiteral("%1 · 降水概率 %2% · 出门记得带伞").arg(weatherText(s.code)).arg(s.chance);
        r.icon = QStringLiteral("umbrella");
        r.active = true;
        r.urgency = 1;
        r.updatedAt = s.startsAt - m_rainLeadMs;
        r.actions = {Action{QStringLiteral("dismiss"), QStringLiteral("知道了"), QStringLiteral("check"), QStringLiteral("primary")}};
        out << r;
    }
    return out;
}

} // namespace island
