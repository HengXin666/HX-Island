// AudioLevels: the real level of what is playing, for the song bars. A PipeWire capture stream on the default output's
// monitor (passive: it never keeps a suspended output awake), a Spectrum of it, 30 band frames a second while sound
// comes out. The stream exists only while some bars on screen ask for it (request) and a song plays; with nothing
// asking it is torn down after a short delay, so a paused or hidden player costs no thread, no wakeup, no redraw.
// Built without libpipewire, or with no PipeWire daemon, `available` stays false and the bars are not drawn.
//   AudioLevels { request(viewer, true) } -> available, audible, bands [0..1] x Spectrum::kBands
#pragma once

#include <QList>
#include <QObject>
#include <QSet>
#include <QTimer>

#include <memory>

namespace island {

class AudioLevels : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged) // frames are arriving from PipeWire
    Q_PROPERTY(bool audible READ audible NOTIFY audibleChanged)       // and they are not silence
    Q_PROPERTY(QList<qreal> bands READ bands NOTIFY bandsChanged)
public:
    explicit AudioLevels(QObject *parent = nullptr);
    ~AudioLevels() override;

    bool available() const { return m_available; }
    bool audible() const { return m_audible; }
    QList<qreal> bands() const { return m_bands; }

    // a viewer (the bars of a playing song on screen) wants levels, or no longer does
    Q_INVOKABLE void request(QObject *viewer, bool on);

    struct Stream; // the PipeWire side (audio_levels.cpp), absent when built without it

signals:
    void availableChanged();
    void audibleChanged();
    void bandsChanged();

private:
    friend struct Stream;
    void sync();
    void start();
    void stop();
    // from the PipeWire thread, queued
    void deliver(const QList<qreal> &bands, bool audible);
    void failed();

    QSet<QObject *> m_viewers;
    QTimer m_stopTimer;
    std::unique_ptr<Stream> m_stream;
    bool m_available = false;
    bool m_audible = false;
    QList<qreal> m_bands;
    qint64 m_startedAt = 0;
    int m_frames = 0;
    qint64 m_lastLog = 0;
};

} // namespace island
