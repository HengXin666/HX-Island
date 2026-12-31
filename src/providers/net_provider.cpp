#include "net_provider.h"

#include <QFile>
#include <QFileInfo>

#include "../core/icons.h"
#include "pxy_parse.h"

namespace island {

QHash<QString, NetBytes> parseNetDev(const QByteArray &text) {
    QHash<QString, NetBytes> out;
    for (const QByteArray &raw : text.split('\n')) {
        const int colon = raw.indexOf(':');
        if (colon < 0)
            continue;
        const QString name = QString::fromLatin1(raw.left(colon).trimmed());
        const QList<QByteArray> f = raw.mid(colon + 1).simplified().split(' ');
        if (name.isEmpty() || f.size() < 9)
            continue;
        out.insert(name, {f.at(0).toULongLong(), f.at(8).toULongLong()});
    }
    return out;
}

NetProvider::NetProvider(QObject *parent, QString procFile, QStringList physical)
    : Provider(parent), m_procFile(std::move(procFile)), m_physical(std::move(physical)) {
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &NetProvider::sample);
}

void NetProvider::setExpanded(bool expanded) {
    if (expanded == m_timer.isActive())
        return;
    if (expanded) {
        sample();
        m_timer.start();
        // a first rate within the hover before the island opens, so the card is there when its pages lock
        QTimer::singleShot(250, this, [this] {
            if (m_timer.isActive())
                sample();
        });
        return;
    }
    m_timer.stop();
    m_havePrev = false;
    const bool had = m_up >= 0;
    m_up = m_down = -1;
    if (had)
        emit cardsChanged();
}

QStringList NetProvider::interfaces(const QHash<QString, NetBytes> &all) const {
    QStringList names;
    for (auto it = all.begin(); it != all.end(); ++it)
        if (m_physical.isEmpty() ? QFileInfo::exists(QStringLiteral("/sys/class/net/%1/device").arg(it.key()))
                                 : m_physical.contains(it.key()))
            names.append(it.key());
    names.sort();
    return names;
}

void NetProvider::sample() {
    QFile f(m_procFile);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const auto all = parseNetDev(f.readAll());
    const QStringList names = interfaces(all);
    NetBytes sum;
    for (const auto &n : names) {
        sum.rx += all.value(n).rx;
        sum.tx += all.value(n).tx;
    }
    const qint64 now = nowMs();
    // a counter that went backwards (an interface left) restarts the window instead of showing a bogus rate
    if (m_havePrev && names == m_names && now > m_prevAt && sum.rx >= m_prev.rx && sum.tx >= m_prev.tx) {
        const double secs = (now - m_prevAt) / 1000.0;
        m_down = qint64((sum.rx - m_prev.rx) / secs);
        m_up = qint64((sum.tx - m_prev.tx) / secs);
        m_updatedAt = now;
        emit cardsChanged();
    }
    m_prev = sum;
    m_prevAt = now;
    m_names = names;
    m_havePrev = true;
}

QList<Card> NetProvider::cards() const {
    if (m_up < 0 || m_names.isEmpty())
        return {};
    Card c;
    c.id = QStringLiteral("net/total");
    c.provider = id();
    c.kind = QStringLiteral("stat");
    c.title = QStringLiteral("网络");
    c.subtitle = m_names.join(QStringLiteral(" · "));
    c.icon = icon::net;
    c.value = QStringLiteral("↑%1  ↓%2").arg(formatRate(m_up), formatRate(m_down));
    c.detail = {{QStringLiteral("up"), formatRate(m_up)}, {QStringLiteral("down"), formatRate(m_down)}};
    c.updatedAt = m_updatedAt;
    return {c};
}

} // namespace island
