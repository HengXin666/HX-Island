// SettingsController: what the settings window (qml/settings/SettingsWindow.qml) reads and writes. Every change is
// written to config.json at once: the file is re-read, only the changed key is set, and the whole file goes back
// atomically (Config::writeRaw), so keys the window does not know survive. The island's ConfigWatcher picks the file
// up and applies it live. The city search asks Open-Meteo's geocoding API, only when the user searches.
//   SettingsController { section: "weather" }  value("providers.weather.city")  setValue(path, v)  searchCity("杭州")
#pragma once

#include <QJsonObject>
#include <QUrl>
#include <functional>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariant>
#include <QVariantList>

class QNetworkAccessManager;
#include <QNetworkReply>


namespace island {

// The island's pages as the settings window lists them: id, title, Lucide icon. Until the merged pages land
// (t1, #54) these are the page kinds of island.js template() plus the tray drawer
QVariantList pageCatalog();
// Every provider with a title and one line on what it reads
QVariantList providerCatalog();

class SettingsController : public QObject {
    Q_OBJECT
    // the section shown: general appearance position pages music focus tasks notify mail calendar quota weather
    // time-island performance wireless about (older names and page keys are mapped by SetRoot.qml)
    Q_PROPERTY(QString section READ section WRITE setSection NOTIFY sectionChanged)
    // bumps on every change: QML bindings that call value() read it first so they re-evaluate
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(QString configPath READ configPath CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    // the pages in their current order: [{ id, title, icon, enabled }]
    Q_PROPERTY(QVariantList pages READ pages NOTIFY changed)
    // [{ id, title, text, enabled }]
    Q_PROPERTY(QVariantList providers READ providers NOTIFY changed)
    // the last write's failure, empty when it went through
    Q_PROPERTY(QString saveError READ saveError NOTIFY changed)
    Q_PROPERTY(bool searching READ searching NOTIFY searchChanged)
    // [{ name, admin1, country, lat, lon, label }]
    Q_PROPERTY(QVariantList cityResults READ cityResults NOTIFY searchChanged)
    Q_PROPERTY(QString searchError READ searchError NOTIFY searchChanged)
    // 消息提醒 › QQ 与其他应用: the notify provider as it really is: "serving" (接管中: the island is the notification
    // server), "mirror" (镜像中: reading the owner's traffic), "none" (on but neither), "off" (provider off), "" unknown
    // (no live hub: fixtures, tests)
    Q_PROPERTY(QString notifyState READ notifyState NOTIFY notifyStateChanged)
public:
    explicit SettingsController(const QString &configPath, QObject *parent = nullptr);

    QString section() const { return m_section; }
    void setSection(const QString &s);
    int revision() const { return m_revision; }
    QString configPath() const { return m_path; }
    QString version() const;
    QVariantList pages() const;
    QVariantList providers() const;
    QString saveError() const { return m_saveError; }
    bool searching() const { return m_searchReply != nullptr; }
    QVariantList cityResults() const { return m_results; }
    QString searchError() const { return m_searchError; }
    QString notifyState() const { return m_notifyState; }
    // main: how to read the live state; call refreshNotifyState() when it may have changed
    void setNotifyProbe(std::function<QString()> probe) {
        m_notifyProbe = std::move(probe);
        refreshNotifyState();
    }
    void refreshNotifyState() {
        const QString s = m_notifyProbe ? m_notifyProbe() : QString();
        if (s != m_notifyState) {
            m_notifyState = s;
            emit notifyStateChanged();
        }
    }

    // the effective value (defaults with the file over them), e.g. "providers.weather.city", "general.hover_switch"
    Q_INVOKABLE QVariant value(const QString &path) const;
    // writes one key; an undefined or null value removes it (the default applies again). False when the write failed
    Q_INVOKABLE bool setValue(const QString &path, const QVariant &value);
    // 开机启动 (general.autostart): writing it also enables / disables the systemd user unit. The command to run
    // (program, args); tests replace launch to see it without starting systemctl
    static QStringList autostartArgs(bool on) {
        return {QStringLiteral("--user"), on ? QStringLiteral("enable") : QStringLiteral("disable"), QStringLiteral("hx-island.service")};
    }
    std::function<void(const QString &, const QStringList &)> launch;
    // several keys in one write ({"providers.weather.city": "杭州", ...}); null removes a key
    Q_INVOKABLE bool setValues(const QVariantMap &values);
    // the weather the island last read for the place set now (the weather cache), for 天气's top card: { place, temp,
    // feels, humidity, wind, code, day, text, high, low, at (ms), unit }; empty when there is none for this place
    Q_INVOKABLE QVariantMap weatherNow() const;
    // 打开 on a feature card: the island shows that page (a daozaiPages key) next time it opens
    Q_INVOKABLE void openPage(const QString &key) { emit pageRequested(key); }
    // pages.order and pages.enabled in one write
    Q_INVOKABLE bool setPages(const QStringList &order, const QVariantMap &enabled);
    Q_INVOKABLE void searchCity(const QString &name);
    // writes city (the result's name) and lat / lon of cityResults[index] in one write
    Q_INVOKABLE bool pickCity(int index);
    Q_INVOKABLE bool clearCity();
    // a file: URL from a file dialog as a path, ~ for the home directory
    Q_INVOKABLE QString pathFromUrl(const QUrl &url) const;
    Q_INVOKABLE QUrl folderOf(const QString &path) const;

    // tests: the network for the city search
    void setNetwork(QNetworkAccessManager *nam) { m_nam = nam; }

signals:
    void sectionChanged();
    void changed();
    void searchChanged();
    void pageRequested(const QString &key);
    void notifyStateChanged();

private:
    bool writeValue(const QString &path, const QVariant &value);
    bool write(const std::function<void(QJsonObject &)> &edit);
    void refresh();

    QString m_path;
    QString m_section = QStringLiteral("general");
    QJsonObject m_effective; // {order, compact, providers, pages, general} with the defaults filled in
    QJsonObject m_raw;
    int m_revision = 0;
    QString m_saveError;
    QNetworkAccessManager *m_nam = nullptr;
    QPointer<QNetworkReply> m_searchReply;
    QVariantList m_results;
    QString m_searchError;
    std::function<QString()> m_notifyProbe;
    QString m_notifyState;
};

} // namespace island
