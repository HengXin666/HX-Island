#include "clip_provider.h"

#include <QClipboard>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSaveFile>

#include "../core/icons.h"

namespace island {

namespace {

const QString kCardId = QStringLiteral("clip/history");
const QString kService = QStringLiteral("org.kde.klipper");
constexpr int kMaxPins = 20;

} // namespace

ClipProvider::ClipProvider(const Config &cfg, QObject *parent)
    : ClipProvider(expandPath(cfg.string(QStringLiteral("clip"), QStringLiteral("pins_file"),
                                         QStringLiteral("$XDG_DATA_HOME/hx-island/clip-pins.json"))),
                   qBound(1, cfg.integer(QStringLiteral("clip"), QStringLiteral("limit"), 30), 200),
                   QDBusConnection::sessionBus(), parent) {}

ClipProvider::ClipProvider(QString pinsFile, int limit, QDBusConnection bus, QObject *parent)
    : Provider(parent), m_pinsFile(std::move(pinsFile)), m_limit(limit), m_bus(std::move(bus)) {
    QFile f(m_pinsFile);
    if (f.open(QIODevice::ReadOnly))
        m_pins = parsePins(f.readAll());
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        // a second guard next to Klipper's own: a copy the island sees marked secret never lists
        QClipboard *cb = app->clipboard();
        connect(cb, &QClipboard::dataChanged, this, [this, cb] {
            if (isSecretCopy(cb->mimeData()))
                markSecret(cb->text());
        });
    }
    if (!m_bus.isConnected())
        return;
    m_bus.connect(kService, QStringLiteral("/klipper"), QStringLiteral("org.kde.klipper.klipper"),
                  QStringLiteral("clipboardHistoryUpdated"), this, SLOT(onHistoryUpdated()));
    m_watcher = new QDBusServiceWatcher(
        kService, m_bus, QDBusServiceWatcher::WatchForRegistration | QDBusServiceWatcher::WatchForUnregistration, this);
    connect(m_watcher, &QDBusServiceWatcher::serviceRegistered, this, &ClipProvider::refresh);
    connect(m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
        m_present = false;
        m_entries.clear();
        emit cardsChanged();
    });
    refresh();
}

void ClipProvider::onHistoryUpdated() {
    m_stale = true;
    if (m_expanded)
        refresh();
}

void ClipProvider::setExpanded(bool expanded) {
    m_expanded = expanded;
    if (expanded && m_stale)
        refresh();
}

void ClipProvider::refresh() {
    if (m_reading || !m_bus.isConnected())
        return;
    m_reading = true;
    m_stale = false;
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(klipperHistoryMessage(), 2000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        m_reading = false;
        const QDBusPendingReply<QStringList> reply = *w;
        if (reply.isError()) {
            if (m_present) {
                m_present = false;
                emit cardsChanged();
            }
            return;
        }
        applyHistory(reply.value());
        if (m_stale && m_expanded) // copied again while the reply was on its way
            refresh();
    });
}

void ClipProvider::applyHistory(const QStringList &menu) {
    const auto next = parseKlipperHistory(menu, m_limit, m_secret);
    if (m_present && next == m_entries)
        return;
    m_present = true;
    m_entries = next;
    m_updatedAt = nowMs();
    QHash<QString, qint64> seen;
    for (const ClipEntry &e : std::as_const(m_entries))
        seen.insert(e.key, m_seen.value(e.key, m_updatedAt));
    for (const QString &p : std::as_const(m_pins))
        if (const auto at = m_seen.constFind(clipKey(p)); at != m_seen.cend())
            seen.insert(at.key(), at.value());
    m_seen = std::move(seen);
    emit cardsChanged();
}

void ClipProvider::markSecret(const QString &text) {
    if (text.isEmpty())
        return;
    const QString key = clipKey(text);
    m_secret.insert(key);
    const auto before = m_entries.size();
    m_entries.removeIf([&](const ClipEntry &e) { return e.key == key; });
    if (m_entries.size() != before)
        emit cardsChanged();
}

void ClipProvider::savePins() const {
    QDir().mkpath(QFileInfo(m_pinsFile).absolutePath());
    QSaveFile f(m_pinsFile);
    if (!f.open(QIODevice::WriteOnly)) {
        qWarning("[clip] cannot write %s", qPrintable(m_pinsFile));
        return;
    }
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner); // pinned texts can be private
    f.write(serializePins(m_pins));
    f.commit();
}

QString ClipProvider::textOf(const QString &key) const {
    for (const QString &p : m_pins)
        if (clipKey(p) == key)
            return p;
    for (const ClipEntry &e : m_entries)
        if (e.key == key)
            return e.text;
    return {};
}

void ClipProvider::activate(const QString &cardId, const QString &actionId) {
    if (cardId != kCardId)
        return;
    const QString verb = actionId.section(QLatin1Char(':'), 0, 0);
    const QString key = actionId.section(QLatin1Char(':'), 1);
    const QString text = textOf(key);
    if (text.isEmpty())
        return;
    if (verb == QLatin1String("copy")) {
        m_bus.call(klipperSetMessage(text), QDBus::NoBlock);
    } else if (verb == QLatin1String("pin")) {
        m_pins.removeAll(text);
        m_pins.prepend(text);
        while (m_pins.size() > kMaxPins)
            m_pins.removeLast();
        savePins();
        emit cardsChanged();
    } else if (verb == QLatin1String("unpin")) {
        if (m_pins.removeAll(text) == 0)
            return;
        savePins();
        emit cardsChanged();
    }
}

QList<Card> ClipProvider::cards() const {
    if (!m_present && m_pins.isEmpty())
        return {};
    Card c;
    c.id = kCardId;
    c.provider = id();
    c.kind = QStringLiteral("clip");
    c.title = QStringLiteral("剪贴板");
    c.subtitle = m_present ? QStringLiteral("点一下重新复制") : QStringLiteral("Klipper 没在运行, 只有固定的");
    c.icon = icon::clip;
    c.updatedAt = m_updatedAt;
    QSet<QString> pinned;
    const auto row = [this](const QString &key, const QString &text, bool pin) {
        return QVariantMap{{QStringLiteral("key"), key},
                           {QStringLiteral("text"), clipPreview(text)},
                           {QStringLiteral("full"), clipExcerpt(text)},
                           {QStringLiteral("chars"), int(text.size())},
                           {QStringLiteral("lines"), int(text.trimmed().count(QLatin1Char('\n')) + 1)},
                           {QStringLiteral("pinned"), pin},
                           {QStringLiteral("at"), m_seen.value(key, 0)}};
    };
    for (const QString &p : m_pins) {
        const QString key = clipKey(p);
        if (m_secret.contains(key))
            continue;
        pinned.insert(key);
        c.items.append(row(key, p, true));
    }
    for (const ClipEntry &e : m_entries)
        if (!pinned.contains(e.key))
            c.items.append(row(e.key, e.text, false));
    c.value = QStringLiteral("%1 条").arg(c.items.size());
    return {c};
}

} // namespace island
