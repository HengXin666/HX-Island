// Weather: Open-Meteo forecast and geocoding replies, IP location (ipwho.is, freeipapi), WMO codes to glyphs and
// words, the next rain from the hourly forecast, the on-disk cache. Pure functions, no network (weather_provider.h)
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QUrl>
#include <QVariantMap>
#include <QtNumeric>
#include <optional>

namespace island {

struct WeatherPlace {
    QString name;   // what the page shows: the city as geocoding or the IP lookup names it
    double lat = 0;
    double lon = 0;
    QString source; // the configured city it was geocoded from, or "ip"
    qint64 resolvedAt = 0;
};

struct WeatherNow {
    double temp = 0;
    double feels = 0;
    int humidity = 0;
    double wind = 0; // km/h
    int windDir = 0; // degrees, where the wind comes from
    int code = 0;    // WMO weather code
    bool isDay = true;
};

struct WeatherDay {
    qint64 date = 0; // local midnight, ms
    double max = 0;
    double min = 0;
    int code = 0;
    int rain = 0; // highest precipitation probability of the day, %
    qint64 sunrise = 0;
    qint64 sunset = 0;
};

struct WeatherHour {
    qint64 at = 0; // start of the hour, ms
    int rain = 0;  // precipitation probability, %
    double precip = 0; // mm
    int code = 0;
    double temp = qQNaN(); // °C, NaN when the reply has no hourly temperature (older caches)
    bool isDay = true;
};

struct Forecast {
    WeatherNow now;
    QList<WeatherDay> days;
    QList<WeatherHour> hours;
};

// The first hour of rain (or snow) to warn about: when it starts, how likely, which weather
struct RainSpell {
    qint64 startsAt = 0; // start of that hour, ms (may be the hour now under way)
    int chance = 0;
    int code = 0;
};

// One result of Open-Meteo's geocoding search, as the settings window lists it
struct GeoMatch {
    QString name;    // 上海
    QString admin1;  // 上海市 (province / state), may be empty
    QString country; // 中国, may be empty
    double lat = 0;
    double lon = 0;
};

std::optional<WeatherPlace> parseGeocode(const QByteArray &json, const QString &city);
// every usable result, in Open-Meteo's order (results without sane coordinates are dropped)
QList<GeoMatch> parseGeocodeMatches(const QByteArray &json);
std::optional<WeatherPlace> parseIpwho(const QByteArray &json);
std::optional<WeatherPlace> parseFreeIpApi(const QByteArray &json);
// either of the two above
std::optional<WeatherPlace> parseIpLocation(const QByteArray &json);
// error: Open-Meteo's own "reason" when it answers {"error": true} (rate limit), else what did not parse
std::optional<Forecast> parseForecast(const QByteArray &json, QString *error = nullptr);

QUrl geocodeUrl(const QString &base, const QString &city, int count = 1);
// fahrenheit: temperatures in °F (temperature_unit=fahrenheit), else Open-Meteo's °C
QUrl forecastUrl(const QString &base, const WeatherPlace &place, bool fahrenheit = false);

// A Lucide name from HX-UI-Qt's set (src/core/icons.h lists them for tst_icons)
QString weatherIcon(int code, bool isDay = true);
QString weatherText(int code);
// drizzle, rain, showers, thunder, snow
bool wetCode(int code);
QString windText(int degrees);

// The first hour from the current one on, within horizonMs of now, whose chance reaches threshold % with wet
// weather; none when it is already wet now (the user can see it) or no such hour
std::optional<RainSpell> nextRain(const Forecast &f, qint64 nowMs, int threshold, qint64 horizonMs);

// card.detail for the weather page (docs/contract.md); detail.hours is every hour of the reply, the page drops the
// ones already over
QVariantMap weatherDetail(const Forecast &f, const WeatherPlace &place, bool failed, bool pill);

// The cache file: the place and Open-Meteo's raw reply with when it was read
struct WeatherCache {
    WeatherPlace place;
    QByteArray forecast;
    qint64 fetchedAt = 0;
    QString unit = QStringLiteral("celsius"); // the temperature unit it was read in (config units)
};
QByteArray weatherCacheJson(const WeatherCache &c);
std::optional<WeatherCache> parseWeatherCache(const QByteArray &json);

} // namespace island
