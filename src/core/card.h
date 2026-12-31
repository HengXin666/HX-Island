// Card and Action: the value types every provider hands to ProviderHub (docs/contract.md)
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace island {

struct Action {
    QString id;
    QString label;
    QString icon;
    QString style = QStringLiteral("plain"); // primary, danger, plain

    bool operator==(const Action &) const = default;
    QVariantMap toVariantMap() const;
    static Action fromJson(const QJsonObject &o);
};

struct Card {
    QString id;       // <provider>/<local id>
    QString provider; // mpris, pxy, voice, webx, hako, top, dbus:<name>
    QString kind;     // media, toggle, approval, progress, reminder, stat, voice
    QString title;
    QString subtitle;
    QString icon;
    QString value;
    double progress = -1.0;
    bool active = false;
    int urgency = 0; // 0 silent, 1 normal, 2 attention, 3 interrupt
    double level = 0.0;
    QList<Action> actions;
    QString openApp;
    // the app the card is about, to tell when its window is already in front (KWin script SetFrontApps): a desktop
    // entry or window class ("mpv", "firefox", "org.kde.elisa"), and its process when known (0 unknown)
    QString app;
    qint64 pid = 0;
    qint64 updatedAt = 0;
    // media only: QML extrapolates position = positionMs + (now - positionAt) * rate while active
    qint64 positionMs = -1;
    qint64 durationMs = -1;
    double rate = 0.0;
    qint64 positionAt = 0;
    // approval only: a text the card asks for (polkit password): prompt, secret, error, identity, busy; empty = none
    QVariantMap input;
    // approval only: who asked (HX-ArchGuard's requester: name, icon, kind, process, pid, id, unverified, trustNote,
    // chain, nodes), display only and already sanitized by the provider; empty = not given
    QVariantMap requester;
    // a provider's own page data beyond the fields above (agenda: the day's timeline, water and focus; weather: now,
    // today and the days ahead; contract.md), display only; empty = none
    QVariantMap detail;
    // a list page's rows, each a map the provider documents (docs/providers.md): notify per app {app, name, icon,
    // unread, rows}; shelf files; clip texts; quota one per AI service (aiquota_parse.h QuotaSource::toVariantMap:
    // name, windows, plan, balance, note, alert). Display only; empty = none
    QVariantList items;

    bool operator==(const Card &) const = default;
    QVariantMap toVariantMap() const;
    // Fields missing from o keep their defaults; id and provider are taken as given
    static Card fromJson(const QJsonObject &o);
};

// Parses a Cards() reply: a JSON array of card objects; invalid entries and entries without id are skipped
QList<Card> cardsFromJson(const QByteArray &json, QString *error = nullptr);

qint64 nowMs();

} // namespace island
