// weather: Open-Meteo / geocoding replies from fixture JSON (tests/data/weather), the next rain, the cache; the
// provider against a loopback fake: reads only on expand, keeps the min gap, backs off after failures, starts from
// its cache without the network, and its one rain timer shows and drops the "rain soon" card
#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <cmath>
#include <optional>

#include "core/icons.h"
#include "providers/weather_parse.h"
#include "providers/weather_provider.h"

using namespace island;

namespace {

QByteArray data(const char *name) {
    QFile f(QStringLiteral(WEATHER_DATA_DIR "/") + QString::fromLatin1(name));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

constexpr qint64 kHour = 3600 * 1000;

// A forecast whose hourly series starts at this hour; rain (code 61) at hour index rainAt with chance, dry now
QByteArray forecastWithRain(int rainAt, int chance) {
    QJsonObject o = QJsonDocument::fromJson(data("forecast.json")).object();
    const qint64 hour0 = QDateTime::currentSecsSinceEpoch() / 3600 * 3600;
    QJsonArray t, p, mm, code;
    for (int i = 0; i < 24; ++i) {
        t.append(double(hour0 + i * 3600));
        p.append(i == rainAt ? chance : 0);
        mm.append(i == rainAt ? 1.2 : 0.0);
        code.append(i == rainAt ? 61 : 3);
    }
    o.insert("hourly", QJsonObject{{"time", t}, {"precipitation_probability", p}, {"precipitation", mm}, {"weather_code", code}});
    QJsonObject cur = o.value("current").toObject();
    cur.insert("weather_code", 3);
    o.insert("current", cur);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

// Routes by path: /search geocoding, /forecast the current forecast (or an error with 429), anything else 500
class FakeWeb : public QTcpServer {
public:
    QByteArray forecast = data("forecast.json");
    bool forecastDown = false;
    QStringList paths;
    FakeWeb() {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection())
                connect(s, &QTcpSocket::readyRead, s, [this, s] { answer(s); });
        });
    }
    QString url(const char *path) const { return QStringLiteral("http://127.0.0.1:%1%2").arg(serverPort()).arg(QLatin1String(path)); }

private:
    void answer(QTcpSocket *s) {
        const QByteArray req = s->readAll();
        const QByteArray path = req.split(' ').value(1).split('?').value(0);
        paths << QString::fromLatin1(path);
        int status = 200;
        QByteArray body;
        if (path == "/search")
            body = data("geocode.json");
        else if (path == "/forecast" && forecastDown)
            status = 429, body = data("error.json");
        else if (path == "/forecast")
            body = forecast;
        else
            status = 500;
        s->write("HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Type: application/json\r\nConnection: close\r\n"
                 "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        s->disconnectFromHost();
    }
};

std::optional<Card> find(const QList<Card> &cards, const QString &id) {
    for (const auto &c : cards)
        if (c.id == id)
            return c;
    return std::nullopt;
}

} // namespace

class TstWeather : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    FakeWeb m_web;

    Config config(QJsonObject extra, const char *cache = "weather.json") {
        QJsonObject w{{"forecast_url", m_web.url("/forecast")}, {"geocode_url", m_web.url("/search")},
                      {"cache_file", m_dir.filePath(QLatin1String(cache))}};
        for (auto it = extra.begin(); it != extra.end(); ++it)
            w.insert(it.key(), it.value());
        return Config::fromJson(QJsonDocument(QJsonObject{{"providers", QJsonObject{{"weather", w}}}}).toJson());
    }

private slots:
    void parsesForecast() {
        const auto f = parseForecast(data("forecast.json"));
        QVERIFY(f);
        QCOMPARE(f->now.temp, 8.2);
        QCOMPARE(f->now.feels, 7.3);
        QCOMPARE(f->now.humidity, 95);
        QCOMPARE(f->now.code, 3);
        QVERIFY(!f->now.isDay);
        QCOMPARE(f->days.size(), 7);
        QCOMPARE(f->days[0].max, 11.6);
        QCOMPARE(f->days[1].min, -2.9);
        QCOMPARE(f->days[0].rain, 43);
        QCOMPARE(f->days[0].sunrise, qint64(1798671137) * 1000);
        QCOMPARE(f->hours.size(), 24);
        const auto d = weatherDetail(*f, {QStringLiteral("上海"), 31.2, 121.5, QStringLiteral("上海"), 0}, false, true);
        QCOMPARE(d.value("place").toString(), QStringLiteral("上海"));
        QCOMPARE(d.value("now").toMap().value("temp").toInt(), 8);
        QCOMPARE(d.value("now").toMap().value("icon").toString(), QStringLiteral("cloud"));
        QCOMPARE(d.value("days").toList().size(), 7);
        QCOMPARE(d.value("days").toList()[1].toMap().value("min").toInt(), -3);
        QVERIFY(d.value("pill").toBool());
        // the fixture predates hourly temperatures: the hours come without one, never as 0°
        QCOMPARE(d.value("hours").toList().size(), 24);
        QVERIFY(!d.value("hours").toList()[0].toMap().contains("temp"));
    }

    void hourlyTemperatures() {
        auto o = QJsonDocument::fromJson(data("forecast.json")).object();
        auto h = o.value("hourly").toObject();
        QJsonArray temps, day;
        for (int i = 0; i < 24; ++i) {
            temps.append(i == 3 ? QJsonValue() : QJsonValue(-38.4 + i));
            day.append(i >= 7 && i < 17 ? 1 : 0);
        }
        h.insert("temperature_2m", temps);
        h.insert("is_day", day);
        o.insert("hourly", h);
        const auto f = parseForecast(QJsonDocument(o).toJson());
        QVERIFY(f);
        QCOMPARE(f->hours[0].temp, -38.4);
        QVERIFY(std::isnan(f->hours[3].temp));
        QVERIFY(!f->hours[0].isDay);
        const auto hours = weatherDetail(*f, {QStringLiteral("x"), 1, 1, QString(), 0}, false, false).value("hours").toList();
        QCOMPARE(hours[0].toMap().value("temp").toInt(), -38);
        QVERIFY(!hours[3].toMap().contains("temp"));
        QCOMPARE(hours[8].toMap().value("icon").toString(), weatherIcon(f->hours[8].code, true));
        QCOMPARE(hours[0].toMap().value("at").toLongLong(), f->hours[0].at);
        // the code and day/night 岛仔's coloured icons are picked by (WeatherIcon, dzweather.js kind)
        QCOMPARE(hours[8].toMap().value("code").toInt(), f->hours[8].code);
        QCOMPARE(hours[0].toMap().value("day").toBool(), false);
        QVERIFY(forecastUrl(QStringLiteral("http://x"), {QStringLiteral("x"), 1, 1, QString(), 0})
                    .query().contains(QStringLiteral("temperature_2m,is_day")));
    }

    void forecastErrorSaysWhy() {
        QString why;
        QVERIFY(!parseForecast(data("error.json"), &why));
        QVERIFY(why.contains(QLatin1String("limit exceeded")));
        QVERIFY(!parseForecast("<html>", &why));
    }

    void locates() {
        const auto g = parseGeocode(data("geocode.json"), QStringLiteral("上海"));
        QVERIFY(g);
        QCOMPARE(g->name, QStringLiteral("上海"));
        QCOMPARE(g->source, QStringLiteral("上海"));
        QVERIFY(qAbs(g->lat - 31.222) < 0.01);
        QVERIFY(!parseGeocode(data("geocode-none.json"), QStringLiteral("不存在")));
        const QString url = forecastUrl("https://x/v1/forecast", *g).toString();
        QVERIFY(url.contains(QLatin1String("forecast_days=7")) && url.contains(QLatin1String("timeformat=unixtime")));
        QVERIFY(geocodeUrl("https://x/search", QStringLiteral("上海")).query(QUrl::FullyDecoded).contains(QStringLiteral("name=上海")));
        QVERIFY(!url.contains(QLatin1String("temperature_unit")));
        QVERIFY(forecastUrl("https://x/v1/forecast", *g, true).toString().contains(QLatin1String("temperature_unit=fahrenheit")));
        QVERIFY(geocodeUrl("https://x/search", QStringLiteral("上海"), 8).query().contains(QLatin1String("count=8")));
    }

    void geocodeMatchesForTheSettingsSearch() {
        const auto m = parseGeocodeMatches(data("geocode.json"));
        QCOMPARE(m.size(), 1);
        QCOMPARE(m[0].name, QStringLiteral("上海"));
        QCOMPARE(m[0].admin1, QStringLiteral("上海市"));
        QCOMPARE(m[0].country, QStringLiteral("中国"));
        QVERIFY(qAbs(m[0].lon - 121.458) < 0.01);
        QVERIFY(parseGeocodeMatches(data("geocode-none.json")).isEmpty());
        QVERIFY(parseGeocodeMatches(R"({"results":[{"name":"x","latitude":0,"longitude":0},{"latitude":1,"longitude":2}]})").isEmpty());
    }

    void glyphsAreBundled() {
        // every code maps onto an icon tst_icons checks against HX-UI-Qt's set
        const QStringList all = icon::all();
        for (int code = 0; code <= 99; ++code)
            for (bool day : {true, false})
                QVERIFY2(all.contains(weatherIcon(code, day)), qPrintable(weatherIcon(code, day)));
        QCOMPARE(weatherText(63), QStringLiteral("中雨"));
        QCOMPARE(windText(0), QStringLiteral("北风"));
        QCOMPARE(windText(256), QStringLiteral("西风"));
        QCOMPARE(windText(-45), QStringLiteral("西北风"));
    }

    void nextRainFromHourly() {
        auto f = *parseForecast(data("forecast.json"));
        const qint64 at0 = qint64(1798649100) * 1000; // the fixture's "now" (00:45 +08)
        QVERIFY(!nextRain(f, at0, 50, 24 * kHour)); // 43 % at most
        const auto r = nextRain(f, at0, 40, 24 * kHour);
        QVERIFY(r);
        QCOMPARE(r->startsAt, qint64(1798707600) * 1000); // 17:00, drizzle 43 %
        QCOMPARE(r->code, 53);
        QVERIFY(!nextRain(f, at0, 40, 6 * kHour)); // beyond the horizon
        // inside the wet hour the spell is that hour, not "now": dismissing it stays dismissed
        QCOMPARE(nextRain(f, qint64(1798709000) * 1000, 40, kHour)->startsAt, qint64(1798707600) * 1000);
        f.now.code = 61; // already raining: nothing to warn about
        QVERIFY(!nextRain(f, at0, 40, 24 * kHour));
    }

    void cacheRoundTrip() {
        const WeatherPlace p{QStringLiteral("上海"), 31.2, 121.5, QStringLiteral("ip"), 77};
        const auto c = parseWeatherCache(weatherCacheJson({p, data("forecast.json"), 1234}));
        QVERIFY(c);
        QCOMPARE(c->fetchedAt, qint64(1234));
        QCOMPARE(c->place.resolvedAt, qint64(77));
        QCOMPARE(parseForecast(c->forecast)->days.size(), 7);
        QVERIFY(!parseWeatherCache("{}"));
        QVERIFY(!parseWeatherCache(weatherCacheJson({p, data("error.json"), 1})));
    }

    void readsOnExpandOnlyAndKeepsTheGap() {
        m_web.paths.clear();
        WeatherProvider w(config({{"city", QStringLiteral("上海")}}, "city.json"));
        QVERIFY(w.cards().isEmpty());
        QTest::qWait(100);
        QVERIFY(m_web.paths.isEmpty()); // nothing at start without a cache
        QSignalSpy done(&w, &WeatherProvider::fetchFinished);
        w.setExpanded(true);
        QTRY_COMPARE(done.size(), 1);
        QVERIFY(done[0][0].toBool());
        QCOMPARE(m_web.paths, QStringList({"/search", "/forecast"}));
        const auto c = find(w.cards(), "weather/now");
        QVERIFY(c);
        QCOMPARE(c->kind, QStringLiteral("weather"));
        QCOMPARE(c->title, QStringLiteral("上海"));
        QCOMPARE(c->value, QStringLiteral("8°"));
        QCOMPARE(c->urgency, 0);
        QCOMPARE(c->detail.value("days").toList().size(), 7);
        QVERIFY(qAbs(w.nextAllowedAt() - nowMs() - 15 * 60 * 1000) < 5000);
        w.setExpanded(false);
        w.setExpanded(true); // inside the 15 min gap: no request
        QTest::qWait(150);
        QCOMPARE(m_web.paths.size(), 2);
        QVERIFY(QFile::exists(m_dir.filePath("city.json")));

        // a new start shows the cache at once, with its time, and keeps the gap: no network
        WeatherProvider again(config({{"city", QStringLiteral("上海")}}, "city.json"));
        const auto cached = find(again.cards(), "weather/now");
        QVERIFY(cached);
        QCOMPARE(cached->updatedAt, c->updatedAt); // the time it was read, shown on the page
        again.setExpanded(true);
        QTest::qWait(150);
        QCOMPARE(m_web.paths.size(), 2);
        // another city: the old cache shows, and the first expand reads at once
        WeatherProvider moved(config({{"city", QStringLiteral("北京")}}, "city.json"));
        QVERIFY(find(moved.cards(), "weather/now"));
        QCOMPARE(moved.nextAllowedAt(), qint64(0));
    }

    void noRequestWhenNoCity() {
        // no city, no lat / lon, auto_locate off (the default): nothing goes out, not even with an old IP cache on disk
        WeatherPlace ip{QStringLiteral("Shanghai"), 31.2, 121.4, QStringLiteral("ip"), nowMs()};
        {
            QFile f(m_dir.filePath("unset.json"));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(weatherCacheJson({ip, data("forecast.json"), nowMs()}));
        }
        m_web.paths.clear();
        WeatherProvider w(config({}, "unset.json"));
        QVERIFY(w.unset());
        QSignalSpy done(&w, &WeatherProvider::fetchFinished);
        w.setExpanded(true);
        QTest::qWait(300);
        w.setExpanded(false);
        w.setExpanded(true);
        QTest::qWait(200);
        QVERIFY2(m_web.paths.isEmpty(), qPrintable(m_web.paths.join(u',')));
        QCOMPARE(done.size(), 0);
        QVERIFY(!w.busy());
        const auto cards = w.cards();
        QCOMPARE(cards.size(), 1);
        const Card &c = cards.first();
        QCOMPARE(c.id, QStringLiteral("weather/now"));
        QCOMPARE(c.kind, QStringLiteral("weather"));
        QCOMPARE(c.subtitle, QStringLiteral("未设置城市"));
        QVERIFY(c.detail.value("unset").toBool());
        QVERIFY(c.value.isEmpty()); // not the cached IP temperature
        QCOMPARE(c.actions.size(), 1);
        QCOMPARE(c.actions.first().id, QStringLiteral("settings:weather"));
        // the old explicit empty city reads the same
        WeatherProvider empty(config({{"city", QStringLiteral("  ")}, {"cities", QJsonValue::Null}}, "unset.json"));
        QVERIFY(empty.unset());
        // the old ip_locate: true (#69) is not a way to locate any more (#152)
        WeatherProvider old(config({{"ip_locate", true}}, "unset.json"));
        QVERIFY(old.unset());
        old.setExpanded(true);
        empty.setExpanded(true);
        QTest::qWait(150);
        QVERIFY(m_web.paths.isEmpty());
    }

    void coordinatesSkipGeocoding() {
        m_web.paths.clear();
        WeatherProvider w(config({{"city", QStringLiteral("杭州")}, {"lat", 30.29365}, {"lon", 120.16142}}, "coords.json"));
        QVERIFY(!w.unset());
        QSignalSpy done(&w, &WeatherProvider::fetchFinished);
        w.setExpanded(true);
        QTRY_COMPARE(done.size(), 1);
        QCOMPARE(m_web.paths, QStringList({"/forecast"}));
        QCOMPARE(find(w.cards(), "weather/now")->title, QStringLiteral("杭州"));
        // the cache is for these coordinates: a restart keeps the gap; other coordinates read at once
        WeatherProvider again(config({{"city", QStringLiteral("杭州")}, {"lat", 30.29365}, {"lon", 120.16142}}, "coords.json"));
        QVERIFY(again.nextAllowedAt() > nowMs());
        WeatherProvider moved(config({{"city", QStringLiteral("宁波")}, {"lat", 29.87}, {"lon", 121.55}}, "coords.json"));
        QCOMPARE(moved.nextAllowedAt(), qint64(0));
        // another unit is another read too
        WeatherProvider fahrenheit(config({{"city", QStringLiteral("杭州")}, {"lat", 30.29365}, {"lon", 120.16142},
                                           {"units", QStringLiteral("fahrenheit")}}, "coords.json"));
        QCOMPARE(fahrenheit.nextAllowedAt(), qint64(0));
    }

    void everyRequestGoesDirect() {
        // the system / env proxy is never used: no weather request leaves through a proxy exit (#152)
        WeatherProvider w(config({{"city", QStringLiteral("上海")}}, "direct.json"));
        QCOMPARE(w.network()->proxy().type(), QNetworkProxy::NoProxy);
        WeatherProvider a(config({{"auto_locate", true}}, "direct.json"));
        QCOMPARE(a.network()->proxy().type(), QNetworkProxy::NoProxy);
    }

    void aConfiguredCityNeverLocates() {
        // a selected city, or only a saved list, with auto_locate on too: the locator is never asked
        const QJsonArray cities{QJsonObject{{"name", QStringLiteral("宁波")}, {"label", QStringLiteral("浙江")}, {"lat", 29.87}, {"lon", 121.55}},
                                QJsonObject{{"name", QStringLiteral("杭州")}, {"lat", 30.29}, {"lon", 120.16}}};
        const QList<QJsonObject> configs{
            QJsonObject{{"auto_locate", true}, {"city", QStringLiteral("上海")}},
            QJsonObject{{"auto_locate", true}, {"cities", cities}},
            QJsonObject{{"auto_locate", true}, {"cities", cities}, {"city", QStringLiteral("杭州")}, {"lat", 30.29}, {"lon", 120.16}},
        };
        for (const QJsonObject &extra : configs) {
            m_web.paths.clear();
            QFile::remove(m_dir.filePath("city.json"));
            WeatherProvider w(config(extra, "city.json"));
            int asked = 0;
            w.setLocator([&asked](auto done) { ++asked; done(std::nullopt); });
            QVERIFY(!w.unset());
            QVERIFY(!w.autoLocating());
            QSignalSpy done(&w, &WeatherProvider::fetchFinished);
            w.setExpanded(true);
            QTRY_COMPARE(done.size(), 1);
            QCOMPARE(asked, 0);
            QVERIFY(!m_web.paths.contains(QStringLiteral("/ipwho")));
            QVERIFY(m_web.paths.endsWith(QStringLiteral("/forecast")));
        }
        // the selected one is used; without one, the first saved city
        {
            WeatherProvider w(config({{"cities", cities}, {"city", QStringLiteral("杭州")}, {"lat", 30.29}, {"lon", 120.16}}, "sel.json"));
            QSignalSpy done(&w, &WeatherProvider::fetchFinished);
            w.setExpanded(true);
            QTRY_COMPARE(done.size(), 1);
            QCOMPARE(find(w.cards(), "weather/now")->title, QStringLiteral("杭州"));
        }
        {
            m_web.paths.clear();
            WeatherProvider w(config({{"cities", cities}}, "first.json"));
            QSignalSpy done(&w, &WeatherProvider::fetchFinished);
            w.setExpanded(true);
            QTRY_COMPARE(done.size(), 1);
            QCOMPARE(m_web.paths, QStringList({"/forecast"})); // its lat / lon: no geocoding
            QCOMPARE(find(w.cards(), "weather/now")->title, QStringLiteral("宁波"));
        }
    }

    void autoLocatesByTheDesktopOnly() {
        // no city, auto_locate on: the desktop's location (the portal, here a stand-in), never an IP lookup
        m_web.paths.clear();
        WeatherProvider w(config({{"auto_locate", true}}, "auto.json"));
        QVERIFY(w.autoLocating());
        int asked = 0;
        w.setLocator([&asked](auto done) { ++asked; done(WeatherPlace{QStringLiteral("当前位置"), 31.2, 121.5, {}, 0}); });
        QSignalSpy done(&w, &WeatherProvider::fetchFinished);
        w.setExpanded(true);
        QTRY_COMPARE(done.size(), 1);
        QCOMPARE(asked, 1);
        QCOMPARE(m_web.paths, QStringList({"/forecast"}));
        QCOMPARE(find(w.cards(), "weather/now")->title, QStringLiteral("当前位置"));
        // no location from the desktop: no guess, the card asks for a city
        QFile::remove(m_dir.filePath("nofix.json"));
        m_web.paths.clear();
        WeatherProvider n(config({{"auto_locate", true}}, "nofix.json"));
        n.setLocator([](auto done) { done(std::nullopt); });
        QSignalSpy nd(&n, &WeatherProvider::fetchFinished);
        n.setExpanded(true);
        QTRY_COMPARE(nd.size(), 1);
        QVERIFY(m_web.paths.isEmpty());
        const Card c = *find(n.cards(), "weather/now");
        QCOMPARE(c.subtitle, QStringLiteral("请在设置里添加城市"));
        QCOMPARE(c.actions.first().id, QStringLiteral("settings:weather"));
    }

    void failuresBackOff() {
        m_web.forecastDown = true;
        WeatherProvider w(config({{"min_gap_ms", 400}, {"city", QStringLiteral("上海")}}, "down.json"));
        QSignalSpy done(&w, &WeatherProvider::fetchFinished);
        w.setExpanded(true);
        QTRY_COMPARE(done.size(), 1);
        QVERIFY(!done[0][0].toBool());
        QVERIFY(w.cards().isEmpty());
        const qint64 first = w.nextAllowedAt() - nowMs();
        QVERIFY2(first > 600 && first <= 1000, qPrintable(QString::number(first))); // floor 1 s
        QTRY_VERIFY_WITH_TIMEOUT(nowMs() >= w.nextAllowedAt(), 3000);
        w.setExpanded(true);
        QTRY_COMPARE(done.size(), 2);
        const qint64 second = w.nextAllowedAt() - nowMs();
        QVERIFY2(second > 1600 && second <= 2000, qPrintable(QString::number(second))); // doubled
        m_web.forecastDown = false;
    }

    void rainCardOnOneTimer() {
        // rain this hour + 1 (so within the 60 min lead): the card shows at once
        m_web.forecast = forecastWithRain(1, 80);
        WeatherProvider w(config({{"min_gap_ms", 0}, {"lat", 31.22}, {"lon", 121.46}}, "rain.json"));
        QSignalSpy done(&w, &WeatherProvider::fetchFinished);
        w.setExpanded(true);
        QTRY_COMPARE(done.size(), 1);
        const auto r = find(w.cards(), "weather/rain");
        QVERIFY(r);
        QCOMPARE(r->kind, QStringLiteral("reminder"));
        QVERIFY(r->active);
        QCOMPARE(r->urgency, 1); // the pill shows it; it does not pop the island open
        QVERIFY(r->subtitle.contains(QLatin1String("80%")));
        QVERIFY(w.rainDueAt() > nowMs()); // the same timer takes it down later
        w.activate("weather/rain", "dismiss");
        QVERIFY(!find(w.cards(), "weather/rain"));
        QCOMPARE(w.rainDueAt(), qint64(0));
        w.setExpanded(true); // the same spell after the next read stays dismissed
        QTRY_COMPARE(done.size(), 2);
        QVERIFY(!find(w.cards(), "weather/rain"));

        // rain in 5 h: no card yet, the timer is due an hour before it starts
        m_web.forecast = forecastWithRain(5, 90);
        w.setExpanded(true);
        QTRY_COMPARE(done.size(), 3);
        QVERIFY(!find(w.cards(), "weather/rain"));
        const qint64 hour0 = QDateTime::currentSecsSinceEpoch() / 3600 * 3600 * 1000;
        QCOMPARE(w.rainDueAt(), hour0 + 4 * kHour);
        m_web.forecast = data("forecast.json");
    }
};

QTEST_GUILESS_MAIN(TstWeather)
#include "tst_weather.moc"
