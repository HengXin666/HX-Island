// Island config: ~/.config/hx-island/config.json (enable/disable providers, their order, per-provider keys)
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace island {

struct Config {
    QStringList order;
    // Templates the collapsed pill may show, highest priority first (island.js template(): approval, voice,
    // reminder, media, progress, proxy, stat). Anything not listed lives only in the expanded view
    QStringList compact;
    QJsonObject providers;

    bool enabled(const QString &id) const;
    QJsonObject section(const QString &id) const;
    QString string(const QString &id, const QString &key, const QString &fallback = {}) const;
    int integer(const QString &id, const QString &key, int fallback) const;
    bool boolean(const QString &id, const QString &key, bool fallback) const;
    int orderOf(const QString &id) const;

    static QString defaultPath();
    static Config defaults();
    static QStringList defaultCompact();
    // Missing or broken file gives defaults; keys present in the file override the defaults one level deep
    static Config load(const QString &path = defaultPath());
    static Config fromJson(const QByteArray &json);
};

// Expands a leading ~ and $HOME / $XDG_RUNTIME_DIR / $XDG_CONFIG_HOME / $XDG_STATE_HOME / $XDG_CACHE_HOME /
// $XDG_DATA_HOME
QString expandPath(const QString &path);
// Newest file (by mtime) in dir whose name matches the wildcard, empty when none
QString newestMatch(const QString &dir, const QString &wildcard);

} // namespace island
