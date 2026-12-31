// clip provider: Klipper's clipboard history (org.kde.klipper /klipper), the newest 30 texts, plus pins the island
// keeps in $XDG_DATA_HOME/hx-island/clip-pins.json. clipboardHistoryUpdated only marks the list stale; it is read when
// the island opens (and once at start), so copying while collapsed costs one flag. No timers.
// Rows: key, text (one line), full (the start as written, for the preview), chars, lines, pinned, at (first seen, ms;
// 0 when not seen since the island started). Actions: copy:<key> (setClipboardContents), pin:<key>, unpin:<key>
#pragma once

#include <QDBusConnection>
#include <QHash>
#include <QSet>
#include <QStringList>

#include "../core/config.h"
#include "../core/provider.h"
#include "clip_parse.h"

class QDBusServiceWatcher;

namespace island {

class ClipProvider : public Provider {
    Q_OBJECT
public:
    ClipProvider(const Config &cfg, QObject *parent = nullptr);
    ClipProvider(QString pinsFile, int limit, QDBusConnection bus, QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("clip"); }
    QList<Card> cards() const override;
    void activate(const QString &cardId, const QString &actionId) override;
    void setExpanded(bool expanded) override;

    // public for tests: a getClipboardHistoryMenu reply, and a copy seen with the password hint
    void applyHistory(const QStringList &menu);
    void markSecret(const QString &text);
    const QList<ClipEntry> &entries() const { return m_entries; }
    const QStringList &pins() const { return m_pins; }
    bool stale() const { return m_stale; }

private slots:
    void onHistoryUpdated();

private:
    void refresh();
    void savePins() const;
    QString textOf(const QString &key) const;

    QString m_pinsFile;
    int m_limit = 30;
    QDBusConnection m_bus;
    QDBusServiceWatcher *m_watcher = nullptr;
    QList<ClipEntry> m_entries;
    QStringList m_pins;
    QSet<QString> m_secret;
    QHash<QString, qint64> m_seen; // key -> when the island first saw that text (Klipper keeps no times)
    bool m_present = false; // Klipper answered
    bool m_stale = false;   // history changed since the last read
    bool m_reading = false;
    bool m_expanded = false;
    qint64 m_updatedAt = 0;
};

} // namespace island
