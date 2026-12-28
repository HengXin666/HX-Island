// dbus provider: name-owner discovery, async Cards(), Changed signal, pushed one-shot cards with expiry
#include "dbus_provider.h"

#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QJsonDocument>
#include <QDBusUnixFileDescriptor>
#include <QJsonArray>
#include <QJsonObject>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace island {

namespace {

const QString kIface = QStringLiteral("org.hx.Island1.Provider");
constexpr int kPushTtlMs = 10'000;

} // namespace

class RemoteWatch : public QObject {
    Q_OBJECT
public:
    RemoteWatch(DbusProvider *owner, QString service) : QObject(owner), m_owner(owner), m_service(std::move(service)) {}
public slots:
    void onChanged() { m_owner->fetchCards(m_service); }

private:
    DbusProvider *m_owner;
    QString m_service;
};

IslandService::IslandService(DbusProvider *owner) : QObject(owner), m_owner(owner) {}

void IslandService::Register(const QString &busName, const QString &objectPath) {
    m_owner->registerRemote(busName, objectPath);
}

QString IslandService::Push(const QString &cardJson) { return m_owner->push(cardJson.toUtf8()); }

void IslandService::SetActiveOutput(const QString &name) {
    if (!name.isEmpty())
        emit m_owner->activeOutputRequested(name);
}

QStringList IslandService::Features() { return {QStringLiteral("input")}; }

void IslandService::SetFullscreenOutputs(const QString &names) {
    emit m_owner->fullscreenOutputsRequested(names.split(QLatin1Char(','), Qt::SkipEmptyParts));
}

void IslandService::SetFrontApps(const QString &json) {
    emit m_owner->frontAppsRequested(frontAppsFromJson(json.toUtf8()));
}

QVariantList frontAppsFromJson(const QByteArray &json) {
    QVariantList out;
    for (const QJsonValue &v : QJsonDocument::fromJson(json).array()) {
        const QJsonObject o = v.toObject();
        const QVariantMap w{{QStringLiteral("pid"), o.value(QLatin1String("pid")).toInteger(0)},
                            {QStringLiteral("app"), o.value(QLatin1String("app")).toString()},
                            {QStringLiteral("cls"), o.value(QLatin1String("cls")).toString()}};
        if (w.value(QStringLiteral("pid")).toLongLong() > 0 || !w.value(QStringLiteral("app")).toString().isEmpty() ||
            !w.value(QStringLiteral("cls")).toString().isEmpty())
            out.append(w);
    }
    return out;
}

QList<Card> remoteCards(const QString &name, const QByteArray &json) {
    const QString provider = QStringLiteral("dbus:") + name;
    QList<Card> out = cardsFromJson(json);
    for (auto &c : out) {
        c.id = provider + QLatin1Char('/') + c.id;
        c.provider = provider;
    }
    return out;
}

Card pushedCard(const QByteArray &json, const QString &fallbackId, qint64 now) {
    const auto o = QJsonDocument::fromJson(json).object();
    Card c = Card::fromJson(o);
    const QString local = c.id.isEmpty() ? fallbackId : c.id;
    c.provider = QStringLiteral("dbus:push");
    c.id = c.provider + QLatin1Char('/') + local;
    if (c.updatedAt == 0)
        c.updatedAt = now;
    if (c.actions.isEmpty())
        c.actions = {{QStringLiteral("dismiss"), QStringLiteral("关闭"), QStringLiteral("close"), QStringLiteral("plain")}};
    return c;
}

DbusProvider::DbusProvider(QObject *parent) : DbusProvider(QDBusConnection::sessionBus(), parent) {}

DbusProvider::DbusProvider(QDBusConnection bus, QObject *parent) : Provider(parent), m_bus(std::move(bus)) {
    if (!m_bus.isConnected())
        return;
    m_service = new IslandService(this);
    m_bus.registerObject(QStringLiteral("/org/hx/Island1"), m_service,
                         QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals);
    m_bus.registerService(QString::fromLatin1(kService));
    m_bus.connect(QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
                  QStringLiteral("org.freedesktop.DBus"), QStringLiteral("NameOwnerChanged"), this,
                  SLOT(onNameOwnerChanged(QString, QString, QString)));
    // seed the active output: the KWin script only reports changes, and it may have reported before the island ran
    const QDBusMessage ask = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"),
                                                            QStringLiteral("org.kde.KWin"), QStringLiteral("activeOutputName"));
    auto *seed = new QDBusPendingCallWatcher(m_bus.asyncCall(ask, 2000), this);
    connect(seed, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QString> reply = *call;
        if (reply.isValid() && !reply.value().isEmpty())
            emit activeOutputRequested(reply.value());
    });
    auto *w = new QDBusPendingCallWatcher(m_bus.interface()->asyncCall(QStringLiteral("ListNames")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QStringList> reply = *call;
        const QString prefix = QString::fromLatin1(kProviderPrefix);
        for (const auto &name : reply.value())
            if (name.startsWith(prefix))
                addRemote(name, QString::fromLatin1(kProviderPath), name.mid(prefix.size()));
    });
}

void DbusProvider::onNameOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner) {
    const QString prefix = QString::fromLatin1(kProviderPrefix);
    if (!oldOwner.isEmpty() && newOwner.isEmpty() && m_remotes.contains(name)) {
        removeRemote(name);
        return;
    }
    if (name.startsWith(prefix) && !newOwner.isEmpty()) {
        removeRemote(name);
        addRemote(name, QString::fromLatin1(kProviderPath), name.mid(prefix.size()));
    }
}

void DbusProvider::registerRemote(const QString &busName, const QString &objectPath) {
    const QString prefix = QString::fromLatin1(kProviderPrefix);
    const QString name = busName.startsWith(prefix) ? busName.mid(prefix.size()) : busName;
    removeRemote(busName);
    addRemote(busName, objectPath.isEmpty() ? QString::fromLatin1(kProviderPath) : objectPath, name);
}

void DbusProvider::addRemote(const QString &service, const QString &path, const QString &name) {
    if (m_remotes.contains(service) || name.isEmpty())
        return;
    auto *watch = new RemoteWatch(this, service);
    m_remotes.insert(service, {name, service, path, {}, watch});
    m_bus.connect(service, path, kIface, QStringLiteral("Changed"), watch, SLOT(onChanged()));
    fetchCards(service);
}

void DbusProvider::removeRemote(const QString &service) {
    const auto it = m_remotes.find(service);
    if (it == m_remotes.end())
        return;
    m_bus.disconnect(service, it->path, kIface, QStringLiteral("Changed"), it->watch, SLOT(onChanged()));
    it->watch->deleteLater();
    const bool had = !it->cards.isEmpty();
    m_remotes.erase(it);
    if (had)
        emit cardsChanged();
}

void DbusProvider::fetchCards(const QString &service) {
    const auto it = m_remotes.constFind(service);
    if (it == m_remotes.constEnd())
        return;
    auto msg = QDBusMessage::createMethodCall(service, it->path, kIface, QStringLiteral("Cards"));
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, service](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QString> reply = *call;
        auto r = m_remotes.find(service);
        if (r == m_remotes.end() || reply.isError())
            return;
        const QList<Card> next = remoteCards(r->name, reply.value().toUtf8());
        if (next == r->cards)
            return;
        r->cards = next;
        emit cardsChanged();
    });
}

QString DbusProvider::push(const QByteArray &json) {
    Card c = pushedCard(json, QStringLiteral("p%1").arg(++m_pushSeq), nowMs());
    dropPushed(c.id);
    m_pushed.append(c);
    const int ttl = QJsonDocument::fromJson(json).object().value(QLatin1String("ttlMs")).toInt(c.urgency >= 3 ? 0 : kPushTtlMs);
    if (ttl > 0) {
        auto *t = new QTimer(this);
        t->setSingleShot(true);
        connect(t, &QTimer::timeout, this, [this, id = c.id] {
            dropPushed(id);
            emit cardsChanged();
        });
        t->start(ttl);
        m_expiry.insert(c.id, t);
    }
    emit cardsChanged();
    return c.id;
}

void DbusProvider::dropPushed(const QString &cardId) {
    m_pushed.removeIf([&](const Card &c) { return c.id == cardId; });
    if (QTimer *t = m_expiry.take(cardId))
        t->deleteLater();
}

QList<Card> DbusProvider::cards() const {
    QList<Card> out = m_pushed;
    for (const auto &r : m_remotes)
        out.append(r.cards);
    return out;
}

void DbusProvider::activate(const QString &cardId, const QString &actionId) {
    if (cardId.startsWith(QLatin1String("dbus:push/"))) {
        dropPushed(cardId);
        if (m_service)
            emit m_service->Activated(cardId, actionId);
        emit cardsChanged();
        return;
    }
    for (const auto &r : std::as_const(m_remotes)) {
        const QString prefix = QStringLiteral("dbus:") + r.name + QLatin1Char('/');
        if (!cardId.startsWith(prefix))
            continue;
        auto msg = QDBusMessage::createMethodCall(r.service, r.path, kIface, QStringLiteral("Activate"));
        msg << cardId.mid(prefix.size()) << actionId;
        m_bus.asyncCall(msg);
        return;
    }
}

// The text goes through a pipe whose read end travels with the call, so it is never in a bus message (a monitor on
// the session bus sees only the fd); written and closed before the call, so the provider reads it without waiting
void DbusProvider::answer(const QString &cardId, const QString &text) {
    for (const auto &r : std::as_const(m_remotes)) {
        const QString prefix = QStringLiteral("dbus:") + r.name + QLatin1Char('/');
        if (!cardId.startsWith(prefix))
            continue;
        int fds[2];
        if (::pipe2(fds, O_CLOEXEC) != 0)
            return;
        QByteArray bytes = text.toUtf8();
        const bool ok = bytes.size() <= 4096 && ::write(fds[1], bytes.constData(), size_t(bytes.size())) == bytes.size();
        std::memset(bytes.data(), 0, size_t(bytes.size()));
        ::close(fds[1]);
        if (ok) {
            auto msg = QDBusMessage::createMethodCall(r.service, r.path, kIface, QStringLiteral("Answer"));
            msg << cardId.mid(prefix.size()) << QVariant::fromValue(QDBusUnixFileDescriptor(fds[0]));
            m_bus.asyncCall(msg);
        }
        ::close(fds[0]); // QDBusUnixFileDescriptor holds its own copy
        return;
    }
}

} // namespace island

#include "dbus_provider.moc"
