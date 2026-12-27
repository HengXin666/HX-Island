// net provider: the machine's real up / down rate over its physical interfaces (/proc/net/dev), read once a second
// only while the island is open; collapsed it reads nothing and shows no card (a stale rate is not shown)
#pragma once

#include <QHash>
#include <QStringList>
#include <QTimer>

#include "../core/provider.h"

namespace island {

struct NetBytes {
    quint64 rx = 0;
    quint64 tx = 0;
};

// /proc/net/dev -> bytes per interface
QHash<QString, NetBytes> parseNetDev(const QByteArray &text);

class NetProvider : public Provider {
    Q_OBJECT
public:
    // physical: the interfaces to sum (empty: those with a /sys/class/net/<if>/device, i.e. real hardware, no lo,
    // docker, veth, bridges or the proxy's tun)
    explicit NetProvider(QObject *parent = nullptr, QString procFile = QStringLiteral("/proc/net/dev"),
                         QStringList physical = {});

    QString id() const override { return QStringLiteral("net"); }
    QList<Card> cards() const override;
    void activate(const QString &, const QString &) override {}
    void setExpanded(bool expanded) override;

    void sample(); // public for tests

private:
    QStringList interfaces(const QHash<QString, NetBytes> &all) const;

    QString m_procFile;
    QStringList m_physical;
    QTimer m_timer;
    bool m_havePrev = false;
    NetBytes m_prev;
    qint64 m_prevAt = 0;
    QStringList m_names;
    qint64 m_up = -1;
    qint64 m_down = -1;
    qint64 m_updatedAt = 0;
};

} // namespace island
