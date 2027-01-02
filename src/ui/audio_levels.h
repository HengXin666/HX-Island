// AudioLevels: the real level of what is playing, for the song bars. A passive PipeWire capture stream (it never keeps
// a suspended output awake) on the monitor of the output the song's player plays to, found in PipeWire's graph from the
// player's pid (audio_route.h) and followed when the player moves; the default output while that is unknown. A Spectrum
// of it gives 60 frames a second while sound comes out: band levels for the bars, loudness and bass, and the
// ambient light's halos (ambient.h, from the per-band light envelopes) as glow = [opacity, dx, dy, grow] x kGlowLayers. The stream exists only while some bars on screen ask for
// it (request) and a song plays; with nothing asking it is torn down after a short delay, so a paused or hidden player
// costs no thread, no wakeup, no redraw. Built without libpipewire, or with no PipeWire daemon, `available` stays
// false and the bars are not drawn.
//   AudioLevels { request(viewer, true, "mpris/hxloli_studio") } -> available, audible, bands [0..1] x Spectrum::kBands,
//                                                                    level, bass, glow
#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QTimer>

#include <array>
#include <memory>

#include "ui/ambient_fx.h"
#include "ui/audio_route.h"

namespace hxui {
class AudioAnalyzer;
}

namespace island {

class AudioLevels : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged) // frames are arriving from PipeWire
    Q_PROPERTY(bool audible READ audible NOTIFY audibleChanged)       // and they are not silence
    Q_PROPERTY(QList<qreal> bands READ bands NOTIFY bandsChanged)
    Q_PROPERTY(qreal level READ level NOTIFY frameChanged)
    Q_PROPERTY(qreal bass READ bass NOTIFY frameChanged)
    Q_PROPERTY(QList<qreal> glow READ glow NOTIFY frameChanged)
    // the ambient light (AmbientLight.qml): kFineBands log bands 40 Hz .. 16 kHz, a count of bass beats so far, and
    // whether a capture stream exists at all (none while nothing asks: paused, hidden, effect off)
    Q_PROPERTY(QList<qreal> fine READ fine NOTIFY frameChanged)
    Q_PROPERTY(int beats READ beats NOTIFY beat)
    Q_PROPERTY(qreal pulse READ pulse NOTIFY frameChanged) // 0..1: the last beat's strength, falling off (Spectrum::kPulseMs)
    Q_PROPERTY(bool capturing READ capturing NOTIFY capturingChanged)
    // HX-UI-Qt's HxAudioAnalyzer fed with the same captured output (#173): the ambient light's HX-UI-Qt styles
    // (CircularSpectrum, SpectrumBars, BeatPulse, HarmonicWaves, Oscilloscope) bind to it as their `analyzer`, so
    // they move exactly as they do in HX-UI-Qt (64 bands with peaks, kick / beatPulse, waveform). It is active only
    // while the capture stream exists: paused or hidden, it analyses and publishes nothing
    Q_PROPERTY(QObject *analyzer READ analyzer CONSTANT)
public:
    explicit AudioLevels(QObject *parent = nullptr);
    ~AudioLevels() override;

    bool available() const { return m_available; }
    bool audible() const { return m_audible; }
    QList<qreal> bands() const { return m_bands; }
    qreal level() const { return m_level; }
    qreal bass() const { return m_bass; }
    QList<qreal> glow() const { return m_glow; }
    QList<qreal> fine() const { return m_fine; }
    int beats() const { return m_beats; }
    qreal pulse() const { return m_pulse; }
    bool capturing() const { return m_stream != nullptr; }
    QObject *analyzer() const;
    int viewers() const { return int(m_viewers.size()); }

    // a viewer (the bars of a playing song on screen) wants levels, or no longer does. source: the song's card id;
    // for "mpris/<name>" the stream listens to the output that player plays to, else to the default output
    Q_INVOKABLE void request(QObject *viewer, bool on, const QString &source = {});
    // screenshots: one still frame of a song at this loudness, with no stream
    void showStill(qreal level, qreal bass, const std::array<float, 3> &light);

    struct Stream; // the PipeWire side (audio_levels.cpp), absent when built without it

signals:
    void availableChanged();
    void audibleChanged();
    void bandsChanged();
    void frameChanged();
    void beat();
    void capturingChanged();

private:
    friend struct Stream;
    void sync();
    void lookUpPlayer(const QString &source);
    void start();
    void stop();
    // from the PipeWire thread, queued
    void deliver(const QList<qreal> &bands, qreal level, qreal bass, const std::array<float, 3> &light, bool audible,
                 bool fineMoved = true);
    // false (and no frameChanged) when level, bass and glow are what is shown already, unless force
    bool setFrame(qreal level, qreal bass, const std::array<float, 3> &light, bool force = false);
    void failed();
    bool deliverFine(const QList<qreal> &fine, qreal pulse, bool hit); // true when fine or pulse moved

    QHash<QObject *, QString> m_viewers; // viewer -> its song's card id
    hxui::AudioAnalyzer *m_analyzer = nullptr; // owned (child); fed from the PipeWire thread (its SPSC ring)
    PlayerHint m_player;
    QTimer m_stopTimer;
    std::unique_ptr<Stream> m_stream;
    bool m_available = false;
    bool m_audible = false;
    QList<qreal> m_bands;
    qreal m_level = 0;
    qreal m_bass = 0;
    QList<qreal> m_glow;
    QList<qreal> m_fine;
    int m_beats = 0;
    qreal m_pulse = 0;
    bool m_still = false;
    qint64 m_startedAt = 0;
    int m_frames = 0;
    qint64 m_lastLog = 0;
};

} // namespace island
