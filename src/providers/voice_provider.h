// voice provider: wxv-ime mic level datagrams; the card lives while datagrams flow and leaves 600 ms after
#pragma once

#include <QSocketNotifier>
#include <QTimer>

#include "../core/config.h"
#include "../core/provider.h"

namespace island {

// One datagram from wxv-ime src/wxime/level.py: one byte per 20 ms frame, 0..255; returns the loudest frame as 0..1
double levelFromDatagram(const QByteArray &datagram);

class VoiceProvider : public Provider {
    Q_OBJECT
public:
    // socketPath empty: no socket, datagrams only through ingest() (tests)
    VoiceProvider(const QString &socketPath, int lingerMs = 600, QObject *parent = nullptr);
    VoiceProvider(const Config &cfg, QObject *parent = nullptr);
    ~VoiceProvider() override;

    QString id() const override { return QStringLiteral("voice"); }
    QList<Card> cards() const override;
    void activate(const QString &, const QString &) override {}

    bool isBound() const { return m_fd >= 0; }
    void ingest(const QByteArray &datagram);

private:
    bool bindSocket(const QString &path);
    void readAll();
    void stop();

    int m_fd = -1;
    QString m_path;
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_linger;
    bool m_live = false;
    double m_level = 0.0;
    qint64 m_startedAt = 0;
};

} // namespace island
