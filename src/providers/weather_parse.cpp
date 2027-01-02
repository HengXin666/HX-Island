// Weather replies and the cache, parsed at the boundary into weather_parse.h's types
#include "weather_parse.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrlQuery>
#include <cmath>

namespace island {

namespace {

QJsonObject object(const QByteArray &json) { return QJsonDocument::fromJson(json).object(); }

bool sane(double lat, double lon) {
    return std::isfinite(lat) && std::isfinite(lon) && std::abs(lat) <= 90 && std::abs(lon) <= 180 &&
           !(lat == 0 && lon == 0);
}

std::optional<WeatherPlace> place(const QString &name, const QJsonValue &lat, const QJsonValue &lon, const QString &source) {
    if (!lat.isDouble() || !lon.isDouble() || !sane(lat.toDouble(), lon.toDouble()))
        return std::nullopt;
    return WeatherPlace{name, lat.toDouble(), lon.toDouble(), source, 0};
}

// Open-Meteo unixtime series value i, as ms
qint64 msAt(const QJsonArray &a, qsizetype i) { return qint64(a.at(i).toDouble()) * 1000; }

QJsonObject placeJson(const WeatherPlace &p) {
    return {{QStringLiteral("name"), p.name}, {QStringLiteral("lat"), p.lat}, {QStringLiteral("lon"), p.lon},
            {QStringLiteral("source"), p.source}, {QStringLiteral("resolvedAt"), double(p.resolvedAt)}};
}

} // namespace

std::optional<WeatherPlace> parseGeocode(const QByteArray &json, const QString &city) {
    const auto results = object(json).value(QLatin1String("results")).toArray();
    if (results.isEmpty())
        return std::nullopt;
    const auto r = results.first().toObject();
    return place(r.value(QLatin1String("name")).toString(city), r.value(QLatin1String("latitude")),
                 r.value(QLatin1String("longitude")), city);
}

QList<GeoMatch> parseGeocodeMatches(const QByteArray &json) {
    QList<GeoMatch> out;
    for (const auto &v : object(json).value(QLatin1String("results")).toArray()) {
        const auto r = v.toObject();
        const QJsonValue lat = r.value(QLatin1String("latitude")), lon = r.value(QLatin1String("longitude"));
        const QString name = r.value(QLatin1String("name")).toString();
        if (name.isEmpty() || !lat.isDouble() || !lon.isDouble() || !sane(lat.toDouble(), lon.toDouble()))
            continue;
        out.append({name, r.value(QLatin1String("admin1")).toString(), r.value(QLatin1String("country")).toString(),
                    lat.toDouble(), lon.toDouble()});
    }
    return out;
}

std::optional<WeatherPlace> parseIpwho(const QByteArray &json) {
    const auto o = object(json);
    if (!o.value(QLatin1String("success")).toBool())
        return std::nullopt;
    return place(o.value(QLatin1String("city")).toString(), o.value(QLatin1String("latitude")),
                 o.value(QLatin1String("longitude")), QStringLiteral("ip"));
}

std::optional<WeatherPlace> parseFreeIpApi(const QByteArray &json) {
    const auto o = object(json);
    return place(o.value(QLatin1String("cityName")).toString(), o.value(QLatin1String("latitude")),
                 o.value(QLatin1String("longitude")), QStringLiteral("ip"));
}

std::optional<WeatherPlace> parseIpLocation(const QByteArray &json) {
    if (auto p = parseIpwho(json))
        return p;
    return parseFreeIpApi(json);
}

std::optional<Forecast> parseForecast(const QByteArray &json, QString *error) {
    const auto o = object(json);
    const auto fail = [error](const QString &why) -> std::optional<Forecast> {
        if (error)
            *error = why;
        return std::nullopt;
    };
    if (o.isEmpty())
        return fail(QStringLiteral("not json"));
    if (o.value(QLatin1String("error")).toBool())
        return fail(o.value(QLatin1String("reason")).toString(QStringLiteral("error")));
    const auto cur = o.value(QLatin1String("current")).toObject();
    if (!cur.value(QLatin1String("temperature_2m")).isDouble())
        return fail(QStringLiteral("no current temperature"));
    Forecast f;
    f.now.temp = cur.value(QLatin1String("temperature_2m")).toDouble();
    f.now.feels = cur.value(QLatin1String("apparent_temperature")).toDouble(f.now.temp);
    f.now.humidity = cur.value(QLatin1String("relative_humidity_2m")).toInt();
    f.now.wind = cur.value(QLatin1String("wind_speed_10m")).toDouble();
    f.now.windDir = cur.value(QLatin1String("wind_direction_10m")).toInt();
    f.now.code = cur.value(QLatin1String("weather_code")).toInt();
    f.now.isDay = cur.value(QLatin1String("is_day")).toInt(1) != 0;

    const auto d = o.value(QLatin1String("daily")).toObject();
    const auto dt = d.value(QLatin1String("time")).toArray();
    const auto col = [&d](const char *k) { return d.value(QLatin1String(k)).toArray(); };
    const auto dmax = col("temperature_2m_max"), dmin = col("temperature_2m_min"), dcode = col("weather_code"),
               drain = col("precipitation_probability_max"), rise = col("sunrise"), set = col("sunset");
    for (qsizetype i = 0; i < dt.size(); ++i) {
        if (!dmax.at(i).isDouble() || !dmin.at(i).isDouble())
            continue;
        f.days.append({msAt(dt, i), dmax.at(i).toDouble(), dmin.at(i).toDouble(), dcode.at(i).toInt(),
                       drain.at(i).toInt(), rise.at(i).isDouble() ? msAt(rise, i) : 0,
                       set.at(i).isDouble() ? msAt(set, i) : 0});
    }

    const auto h = o.value(QLatin1String("hourly")).toObject();
    const auto ht = h.value(QLatin1String("time")).toArray();
    const auto hrain = h.value(QLatin1String("precipitation_probability")).toArray(),
               hmm = h.value(QLatin1String("precipitation")).toArray(), hcode = h.value(QLatin1String("weather_code")).toArray(),
               htemp = h.value(QLatin1String("temperature_2m")).toArray(), hday = h.value(QLatin1String("is_day")).toArray();
    for (qsizetype i = 0; i < ht.size(); ++i)
        f.hours.append({msAt(ht, i), hrain.at(i).toInt(), hmm.at(i).toDouble(), hcode.at(i).toInt(),
                        htemp.at(i).isDouble() ? htemp.at(i).toDouble() : qQNaN(), hday.at(i).toInt(1) != 0});
    return f;
}

QUrl geocodeUrl(const QString &base, const QString &city, int count) {
    QUrl u(base);
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("name"), city);
    q.addQueryItem(QStringLiteral("count"), QString::number(qBound(1, count, 100)));
    q.addQueryItem(QStringLiteral("language"), QStringLiteral("zh"));
    q.addQueryItem(QStringLiteral("format"), QStringLiteral("json"));
    u.setQuery(q);
    return u;
}

QUrl forecastUrl(const QString &base, const WeatherPlace &place, bool fahrenheit) {
    QUrl u(base);
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("latitude"), QString::number(place.lat, 'f', 4));
    q.addQueryItem(QStringLiteral("longitude"), QString::number(place.lon, 'f', 4));
    q.addQueryItem(QStringLiteral("current"), QStringLiteral("temperature_2m,apparent_temperature,relative_humidity_2m,"
                                                             "wind_speed_10m,wind_direction_10m,weather_code,is_day"));
    q.addQueryItem(QStringLiteral("hourly"),
                   QStringLiteral("precipitation_probability,precipitation,weather_code,temperature_2m,is_day"));
    q.addQueryItem(QStringLiteral("daily"), QStringLiteral("weather_code,temperature_2m_max,temperature_2m_min,"
                                                           "precipitation_probability_max,sunrise,sunset"));
    q.addQueryItem(QStringLiteral("timezone"), QStringLiteral("auto"));
    q.addQueryItem(QStringLiteral("forecast_days"), QStringLiteral("7"));
    q.addQueryItem(QStringLiteral("forecast_hours"), QStringLiteral("24"));
    q.addQueryItem(QStringLiteral("timeformat"), QStringLiteral("unixtime"));
    if (fahrenheit)
        q.addQueryItem(QStringLiteral("temperature_unit"), QStringLiteral("fahrenheit"));
    u.setQuery(q);
    return u;
}

QString weatherIcon(int code, bool isDay) {
    if (code == 0)
        return isDay ? QStringLiteral("sun") : QStringLiteral("moon");
    if (code <= 2)
        return isDay ? QStringLiteral("cloud-sun") : QStringLiteral("cloud-moon");
    if (code == 3)
        return QStringLiteral("cloud");
    if (code == 45 || code == 48)
        return QStringLiteral("cloud-fog");
    if (code >= 51 && code <= 57)
        return QStringLiteral("cloud-drizzle");
    if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82))
        return QStringLiteral("cloud-rain");
    if ((code >= 71 && code <= 77) || code == 85 || code == 86)
        return QStringLiteral("cloud-snow");
    if (code >= 95)
        return QStringLiteral("cloud-lightning");
    return QStringLiteral("cloud");
}

QString weatherText(int code) {
    switch (code) {
    case 0: return QStringLiteral("晴");
    case 1: return QStringLiteral("晴间多云");
    case 2: return QStringLiteral("多云");
    case 3: return QStringLiteral("阴");
    case 45: case 48: return QStringLiteral("雾");
    case 51: case 53: case 55: return QStringLiteral("毛毛雨");
    case 56: case 57: return QStringLiteral("冻毛毛雨");
    case 61: return QStringLiteral("小雨");
    case 63: return QStringLiteral("中雨");
    case 65: return QStringLiteral("大雨");
    case 66: case 67: return QStringLiteral("冻雨");
    case 71: return QStringLiteral("小雪");
    case 73: return QStringLiteral("中雪");
    case 75: return QStringLiteral("大雪");
    case 77: return QStringLiteral("雪粒");
    case 80: return QStringLiteral("小阵雨");
    case 81: return QStringLiteral("阵雨");
    case 82: return QStringLiteral("强阵雨");
    case 85: case 86: return QStringLiteral("阵雪");
    case 95: return QStringLiteral("雷阵雨");
    case 96: case 99: return QStringLiteral("雷阵雨伴冰雹");
    default: return QStringLiteral("未知");
    }
}

bool wetCode(int code) { return (code >= 51 && code <= 67) || (code >= 71 && code <= 86) || code >= 95; }

QString windText(int degrees) {
    static const char *const names[] = {"北风", "东北风", "东风", "东南风", "南风", "西南风", "西风", "西北风"};
    const int i = int(std::lround(((degrees % 360) + 360) % 360 / 45.0)) % 8;
    return QString::fromUtf8(names[i]);
}

std::optional<RainSpell> nextRain(const Forecast &f, qint64 nowMs, int threshold, qint64 horizonMs) {
    if (wetCode(f.now.code))
        return std::nullopt;
    constexpr qint64 hour = 3600 * 1000;
    for (const auto &h : f.hours) {
        if (h.at + hour <= nowMs)
            continue; // over
        if (h.at > nowMs + horizonMs)
            break;
        if (h.rain >= threshold && (wetCode(h.code) || h.precip > 0))
            return RainSpell{h.at, h.rain, wetCode(h.code) ? h.code : 61};
    }
    return std::nullopt;
}

QVariantMap weatherDetail(const Forecast &f, const WeatherPlace &place, bool failed, bool pill) {
    const auto deg = [](double v) { return int(std::lround(v)); };
    QVariantList days;
    for (const auto &d : f.days)
        days.append(QVariantMap{{QStringLiteral("date"), d.date},
                                {QStringLiteral("max"), deg(d.max)},
                                {QStringLiteral("min"), deg(d.min)},
                                {QStringLiteral("code"), d.code},
                                {QStringLiteral("icon"), weatherIcon(d.code)},
                                {QStringLiteral("text"), weatherText(d.code)},
                                {QStringLiteral("rain"), d.rain}});
    QVariantList hours;
    for (const auto &h : f.hours) {
        QVariantMap m{{QStringLiteral("at"), h.at},
                      {QStringLiteral("rain"), h.rain},
                      {QStringLiteral("code"), h.code},
                      {QStringLiteral("day"), h.isDay},
                      {QStringLiteral("icon"), weatherIcon(h.code, h.isDay)}};
        if (std::isfinite(h.temp))
            m.insert(QStringLiteral("temp"), deg(h.temp));
        hours.append(m);
    }
    const WeatherDay today = f.days.value(0);
    return {{QStringLiteral("place"), place.name},
            {QStringLiteral("failed"), failed},
            {QStringLiteral("pill"), pill},
            {QStringLiteral("now"), QVariantMap{{QStringLiteral("temp"), deg(f.now.temp)},
                                                {QStringLiteral("feels"), deg(f.now.feels)},
                                                {QStringLiteral("humidity"), f.now.humidity},
                                                {QStringLiteral("wind"), deg(f.now.wind)},
                                                {QStringLiteral("windDir"), f.now.windDir},
                                                {QStringLiteral("windText"), windText(f.now.windDir)},
                                                {QStringLiteral("code"), f.now.code},
                                                {QStringLiteral("day"), f.now.isDay},
                                                {QStringLiteral("icon"), weatherIcon(f.now.code, f.now.isDay)},
                                                {QStringLiteral("text"), weatherText(f.now.code)}}},
            {QStringLiteral("sunrise"), today.sunrise},
            {QStringLiteral("sunset"), today.sunset},
            {QStringLiteral("days"), days},
            {QStringLiteral("hours"), hours}};
}

QByteArray weatherCacheJson(const WeatherCache &c) {
    const QJsonObject o{{QStringLiteral("version"), 1},
                        {QStringLiteral("fetchedAt"), double(c.fetchedAt)},
                        {QStringLiteral("unit"), c.unit},
                        {QStringLiteral("place"), placeJson(c.place)},
                        {QStringLiteral("forecast"), QJsonDocument::fromJson(c.forecast).object()}};
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

std::optional<WeatherCache> parseWeatherCache(const QByteArray &json) {
    const auto o = object(json);
    if (o.value(QLatin1String("version")).toInt() != 1)
        return std::nullopt;
    const auto p = o.value(QLatin1String("place")).toObject();
    auto pl = place(p.value(QLatin1String("name")).toString(), p.value(QLatin1String("lat")), p.value(QLatin1String("lon")),
                    p.value(QLatin1String("source")).toString());
    if (!pl)
        return std::nullopt;
    pl->resolvedAt = qint64(p.value(QLatin1String("resolvedAt")).toDouble());
    WeatherCache c{*pl, QJsonDocument(o.value(QLatin1String("forecast")).toObject()).toJson(QJsonDocument::Compact),
                   qint64(o.value(QLatin1String("fetchedAt")).toDouble()),
                   o.value(QLatin1String("unit")).toString(QStringLiteral("celsius"))};
    if (!parseForecast(c.forecast))
        return std::nullopt;
    return c;
}

} // namespace island
