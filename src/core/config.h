// Island config: ~/.config/hx-island/config.json (enable/disable providers, their order, per-provider keys)
#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

class QFileSystemWatcher;

namespace island {

struct Config {
    QStringList order;
    // Templates the collapsed pill may show, highest priority first (island.js template(): approval, voice,
    // reminder, media, progress, proxy, stat). Anything not listed lives only in the expanded view
    QStringList compact;
    QJsonObject providers;
    // the island's pages (settings window 页面管理, applied by the expanded view): order = page ids in display
    // order, unlisted pages after them in the island's own order; enabled = {page id: bool}, unlisted = on
    QJsonObject pages;
    // the rest of the settings window's 通用: hover_switch (hovering a page glyph ~200 ms switches to it)
    QJsonObject general;
    // settings 外观: shape notch (刘海, default, hangs from the screen's top edge) | capsule (胶囊, floats below it)
    QJsonObject appearance;
    // settings 位置: display "" (the focused window's screen, default) | "primary" (always the primary screen)
    QJsonObject position;

    bool enabled(const QString &id) const;
    QJsonObject section(const QString &id) const;
    QString string(const QString &id, const QString &key, const QString &fallback = {}) const;
    int integer(const QString &id, const QString &key, int fallback) const;
    bool boolean(const QString &id, const QString &key, bool fallback) const;
    int orderOf(const QString &id) const;
    QStringList pageOrder() const;
    bool pageEnabled(const QString &id) const;
    // the page a provider only exists for ("" = none): enabled(id) is false while that page is off
    static QString pageOfProvider(const QString &id);
    // a page with no pages.enabled entry: on, except 置物架
    static bool pageOnByDefault(const QString &page);
    bool hoverSwitch() const;
    QString islandShape() const;

    static QString defaultPath();
    static Config defaults();
    static QStringList defaultCompact();
    // 消息与提示 › 不显示在消息栏的应用 (messenger.exclude): the system's own notifiers (power, network, updates, devices,
    // KDE / Plasma itself) that are no message source; an app is matched by its desktop entry id or app_name,
    // case-insensitively. The settings window shows this list until the user edits it
    static QStringList defaultMessengerExclude();
    // Missing or broken file gives defaults; keys present in the file override the defaults one level deep
    static Config load(const QString &path = defaultPath());
    static Config fromJson(const QByteArray &json);

    // The file as written, without defaults: the settings window edits this and writes it back whole, so keys it
    // does not know (or the user added by hand) survive. Missing or broken file: an empty object
    static QJsonObject readRaw(const QString &path = defaultPath());
    // Atomic (QSaveFile: a temp file renamed over the old one), mode 0600, creates the directory; false on failure
    static bool writeRaw(const QJsonObject &root, const QString &path = defaultPath());
    // Older weather keys put right (#152): ip_locate / ip_urls go (IP locating is gone; auto_locate is not turned on
    // for them), a cities that is not a list (null, written by the old settings window) goes, and a selected city
    // that is not in cities is added to its front. true when root changed
    static bool migrateWeather(QJsonObject &root);
    // migrateWeather on the file, written back only when something changed
    static void migrateFile(const QString &path = defaultPath());
    // "providers.weather.city" -> root["providers"]["weather"]["city"]; undefined when a step is missing
    static QJsonValue valueAt(const QJsonObject &root, const QString &dotted);
    // sets it, making the objects on the way; an undefined value removes the key
    static void setValueAt(QJsonObject &root, const QString &dotted, const QJsonValue &value);
};

// Watches the config file (and its directory: editors and QSaveFile replace the file, which drops the watch) and
// emits changed() with the new config 200 ms after the last change, only when it really differs
class ConfigWatcher : public QObject {
    Q_OBJECT
public:
    explicit ConfigWatcher(const Config &current, const QString &path = Config::defaultPath(), QObject *parent = nullptr);
    const Config &current() const { return m_current; }
    // re-read now (tests; the settings window after it wrote)
    void reload();

signals:
    void changed(const island::Config &next, const island::Config &previous);

private:
    void arm();

    QString m_path;
    Config m_current;
    QByteArray m_lastBytes;
    QFileSystemWatcher *m_fs = nullptr;
    QTimer m_settle;
};

bool operator==(const Config &a, const Config &b);

// Expands a leading ~ and $HOME / $XDG_RUNTIME_DIR / $XDG_CONFIG_HOME / $XDG_STATE_HOME / $XDG_CACHE_HOME /
// $XDG_DATA_HOME
QString expandPath(const QString &path);
// Newest file (by mtime) in dir whose name matches the wildcard, empty when none
QString newestMatch(const QString &dir, const QString &wildcard);

} // namespace island

Q_DECLARE_METATYPE(island::Config)
