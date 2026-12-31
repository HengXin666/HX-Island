// weather provider: Open-Meteo's current weather and 7 days, read only when the island expands (at most every
// 15 min, failures back off), cached on disk; a one-shot "rain soon" card from the cached hourly forecast
#pragma once

#include <QPointer>
#include <QTimer>
#include <functional>
#include <optional>

#include "../core/config.h"
#include "../core/provider.h"
#include "weather_parse.h"

class QNetworkAccessManager;
class QNetworkReply;

namespace island {

class WeatherProvider : public Provider {
    Q_OBJECT
public:
    WeatherProvider(const Config &cfg, QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("weather"); }
    QList<Card> cards() const override;
    void activate(const QString &cardId, const QString &actionId) override;
    void setExpanded(bool expanded) override;

    // the earliest moment the next read may start (tests)
    qint64 nextAllowedAt() const { return m_nextAllowed; }
    bool busy() const { return m_phase != Phase::Idle; }
    // when the rain card is due, 0 when none is armed (tests)
    qint64 rainDueAt() const { return m_rainTimer.isActive() ? m_rainDue : 0; }

signals:
    void fetchFinished(bool ok); // tests

private:
    enum class Phase { Idle, Locating, Fetching };
    struct RainAlert {
        RainSpell spell;
        bool shown = false;
    };

    void start();
    void locate(const QStringList &urls);
    void fetchForecast();
    void finish(bool ok);
    void get(const QUrl &url, std::function<void(bool ok, const QByteArray &body)> done);
    void loadCache();
    void saveCache(const QByteArray &body) const;
    void armRain(qint64 now);
    void onRainTimer();

    QString m_city;
    bool m_pill = false;
    QString m_cacheFile;
    QString m_forecastUrl;
    QString m_geocodeUrl;
    QStringList m_ipUrls;
    int m_minGapMs = 15 * 60 * 1000;
    int m_rainThreshold = 50;
    qint64 m_rainLeadMs = 60 * 60 * 1000;

    QNetworkAccessManager *m_nam = nullptr;
    Phase m_phase = Phase::Idle;
    std::optional<WeatherPlace> m_place;
    std::optional<Forecast> m_forecast;
    qint64 m_fetchedAt = 0;
    bool m_failed = false;
    int m_failures = 0;
    qint64 m_nextAllowed = 0;

    // the one timer: shows the rain card when it is due, then takes it down once the rain has started an hour ago
    QTimer m_rainTimer;
    qint64 m_rainDue = 0;
    std::optional<RainAlert> m_rain;
    qint64 m_rainDismissed = 0; // the spell (its startsAt) the user already said 知道了 to
};

} // namespace island
