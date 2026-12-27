#include "ui/audio_levels.h"

#include <QDateTime>
#include <QMetaObject>

#include <algorithm>

#include "ui/spectrum.h"

#ifdef HAS_PIPEWIRE
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#endif

namespace island {

namespace {
constexpr int kRate = 48000;
constexpr int kStopDelayMs = 800; // compact bars hand over to the page's bars without a restart
constexpr int kLogForMs = 3000;   // the first seconds of each run are logged once a second
} // namespace

#ifdef HAS_PIPEWIRE
struct AudioLevels::Stream {
    AudioLevels *owner;
    pw_thread_loop *loop = nullptr;
    pw_stream *stream = nullptr;
    spa_hook listener{};
    Spectrum spectrum{kRate};
    bool announced = false;

    explicit Stream(AudioLevels *o) : owner(o) {}

    static void onProcess(void *data) {
        auto *s = static_cast<Stream *>(data);
        pw_buffer *b = pw_stream_dequeue_buffer(s->stream);
        if (!b)
            return;
        const spa_data &d = b->buffer->datas[0];
        if (d.data && d.chunk) {
            const uint32_t offset = std::min(d.chunk->offset, d.maxsize);
            const uint32_t size = std::min(d.chunk->size, d.maxsize - offset);
            const auto *samples = reinterpret_cast<const float *>(static_cast<const uint8_t *>(d.data) + offset);
            // one quantum can complete more than one frame: only the newest is drawn
            Spectrum::Frame last;
            bool have = false;
            s->spectrum.push(samples, size / sizeof(float), [&](const Spectrum::Frame &f) {
                last = f;
                have = true;
            });
            if (have || !s->announced) {
                s->announced = true;
                const QList<qreal> bands = have ? QList<qreal>(last.bands.begin(), last.bands.end()) : QList<qreal>();
                const bool audible = have && last.audible;
                QMetaObject::invokeMethod(s->owner, [o = s->owner, bands, audible] { o->deliver(bands, audible); },
                                          Qt::QueuedConnection);
            }
        }
        pw_stream_queue_buffer(s->stream, b);
    }

    static void onState(void *data, pw_stream_state, pw_stream_state state, const char *error) {
        auto *s = static_cast<Stream *>(data);
        if (state == PW_STREAM_STATE_ERROR) {
            qWarning("[levels] PipeWire stream error: %s", error ? error : "?");
            QMetaObject::invokeMethod(s->owner, [o = s->owner] { o->failed(); }, Qt::QueuedConnection);
        }
    }

    bool open() {
        static const bool inited = [] {
            pw_init(nullptr, nullptr);
            return true;
        }();
        Q_UNUSED(inited);
        static const pw_stream_events events = [] {
            pw_stream_events e{};
            e.version = PW_VERSION_STREAM_EVENTS;
            e.state_changed = &Stream::onState;
            e.process = &Stream::onProcess;
            return e;
        }();
        loop = pw_thread_loop_new("hx-island-levels", nullptr);
        if (!loop)
            return false;
        pw_properties *props = pw_properties_new(PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Capture",
                                                 PW_KEY_STREAM_CAPTURE_SINK, "true", PW_KEY_NODE_PASSIVE, "true",
                                                 PW_KEY_NODE_NAME, "hx-island-levels", PW_KEY_NODE_DESCRIPTION,
                                                 "HX-Island song bars", PW_KEY_APP_NAME, "HX-Island",
                                                 PW_KEY_NODE_LATENCY, "1024/48000", nullptr);
        pw_thread_loop_lock(loop);
        stream = pw_stream_new_simple(pw_thread_loop_get_loop(loop), "hx-island-levels", props, &events, this);
        bool ok = stream != nullptr;
        if (ok) {
            uint8_t buffer[512];
            spa_pod_builder builder = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
            spa_audio_info_raw info{};
            info.format = SPA_AUDIO_FORMAT_F32;
            info.rate = kRate;
            info.channels = 1; // PipeWire mixes the output down for us
            info.position[0] = SPA_AUDIO_CHANNEL_MONO;
            const spa_pod *params[1] = {spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat, &info)};
            ok = pw_stream_connect(stream, PW_DIRECTION_INPUT, PW_ID_ANY,
                                   pw_stream_flags(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS), params,
                                   1) == 0;
        }
        pw_thread_loop_unlock(loop);
        return ok && pw_thread_loop_start(loop) == 0;
    }

    ~Stream() {
        if (loop)
            pw_thread_loop_stop(loop);
        if (stream)
            pw_stream_destroy(stream);
        if (loop)
            pw_thread_loop_destroy(loop);
    }
};
#else
struct AudioLevels::Stream {
    explicit Stream(AudioLevels *) {}
    bool open() { return false; }
};
#endif

AudioLevels::AudioLevels(QObject *parent) : QObject(parent), m_bands(Spectrum::kBands, 0.0) {
    m_stopTimer.setSingleShot(true);
    m_stopTimer.setInterval(kStopDelayMs);
    connect(&m_stopTimer, &QTimer::timeout, this, &AudioLevels::stop);
}

AudioLevels::~AudioLevels() = default;

void AudioLevels::request(QObject *viewer, bool on) {
    if (!viewer)
        return;
    if (on && !m_viewers.contains(viewer)) {
        m_viewers.insert(viewer);
        connect(viewer, &QObject::destroyed, this, [this, viewer] {
            m_viewers.remove(viewer);
            sync();
        });
    } else if (!on && m_viewers.remove(viewer)) {
        disconnect(viewer, &QObject::destroyed, this, nullptr);
    }
    sync();
}

void AudioLevels::sync() {
    if (m_viewers.isEmpty()) {
        if (m_stream && !m_stopTimer.isActive())
            m_stopTimer.start();
        return;
    }
    m_stopTimer.stop();
    if (!m_stream)
        start();
}

void AudioLevels::start() {
    auto s = std::make_unique<Stream>(this);
    if (!s->open()) {
#ifdef HAS_PIPEWIRE
        qWarning("[levels] no PipeWire: song bars hidden");
#else
        qInfo("[levels] built without PipeWire: song bars hidden");
#endif
        return;
    }
    m_stream = std::move(s);
    m_startedAt = m_lastLog = QDateTime::currentMSecsSinceEpoch();
    m_frames = 0;
    qInfo("[levels] start: default output monitor, %d bands", Spectrum::kBands);
}

void AudioLevels::stop() {
    if (!m_stream)
        return;
    m_stream.reset();
    const double secs = (QDateTime::currentMSecsSinceEpoch() - m_startedAt) / 1000.0;
    qInfo("[levels] stop after %.1f s, %d frames drawn", secs, m_frames);
    m_bands = QList<qreal>(Spectrum::kBands, 0.0);
    emit bandsChanged();
    if (m_audible) {
        m_audible = false;
        emit audibleChanged();
    }
    if (m_available) {
        m_available = false;
        emit availableChanged();
    }
}

void AudioLevels::failed() {
    // stays down until every viewer has gone and one asks again: no restart loop against a broken daemon
    stop();
}

void AudioLevels::deliver(const QList<qreal> &bands, bool audible) {
    if (!m_stream)
        return;
    if (!m_available) {
        m_available = true;
        emit availableChanged();
    }
    if (!bands.isEmpty() && bands != m_bands) {
        m_bands = bands;
        ++m_frames;
        emit bandsChanged();
    }
    if (audible != m_audible) {
        m_audible = audible;
        emit audibleChanged();
        qInfo("[levels] %s", audible ? "sound" : "silent: bars still");
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_startedAt <= kLogForMs && now - m_lastLog >= 1000) {
        const double secs = (now - m_startedAt) / 1000.0;
        QString line;
        for (qreal b : std::as_const(m_bands))
            line += QString::number(b, 'f', 2) + QLatin1Char(' ');
        qInfo("[levels] %.1f frames/s, bands %s", secs > 0 ? m_frames / secs : 0.0, qPrintable(line.trimmed()));
        m_lastLog = now;
    }
}

} // namespace island
