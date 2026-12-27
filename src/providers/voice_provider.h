// voice provider: wxv-ime mic level datagrams, smoothed (SpeechMeter); the card lives while datagrams flow and leaves
// 600 ms after
#pragma once

#include <QSocketNotifier>
#include <QTimer>

#include "../core/config.h"
#include "../core/provider.h"

namespace island {

// The speaking indicator from wxv-ime src/wxime/level.py datagrams (one byte per 20 ms frame, 0..255 on a log scale):
// an envelope that rises in ~100 ms and falls in ~350 ms, and a speaking gate with hysteresis (starts above 0.25, stops
// after 300 ms under 0.1). level() is 0 while silent, so silence draws flat and speech stands out.
//   SpeechMeter m; m.feed(datagram); m.level(); m.speaking
struct SpeechMeter {
    double envelope = 0.0;
    bool speaking = false;
    int quietFrames = 0;
    void feed(const QByteArray &frames);
    double level() const;
};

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
    SpeechMeter m_meter;
    qint64 m_startedAt = 0;
};

} // namespace island
