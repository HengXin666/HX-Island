#include "ui/audio_levels.h"

#include <QDateTime>
#include <QMetaObject>

#include <algorithm>
#include <atomic>
#include <cmath>

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

#include "ui/ambient.h"
#include "ui/audio_route.h"
#include "ui/spectrum.h"

#include "audio/audioanalyzer.h" // HX-UI-Qt

#ifdef HAS_PIPEWIRE
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#endif

namespace island {

namespace {
constexpr int kRate = 48000;
constexpr int kStopDelayMs = 800; // compact bars hand over to the page's bars without a restart
constexpr int kLogForMs = 3000;   // the first seconds of each run are logged once a second
// a frame that moves nothing on screen by more than this (0..1 units) is not posted to the GUI: a sink that keeps
// running on near-silence (a paused tab holding its stream) would otherwise rebind the strips, glow and ribbon
// ~47 times a second for nothing (#117 row 14)
constexpr float kStillEps = 1.f / 512;

template <typename A> bool closeAll(const A &a, const A &b) {
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::abs(float(a[i]) - float(b[i])) > kStillEps)
            return false;
    return true;
}
// HX_ISLAND_AUDIOLOG=1: one line per analysed frame (time, level, bass, pulse, flux / threshold, beat), to line the
// light up against the drum (#134)
const bool kFrameLog = qEnvironmentVariableIntValue("HX_ISLAND_AUDIOLOG") > 0;
} // namespace

#ifdef HAS_PIPEWIRE
struct AudioLevels::Stream {
    AudioLevels *owner;
    pw_thread_loop *loop = nullptr;
    pw_context *context = nullptr;
    pw_core *core = nullptr;
    pw_registry *registry = nullptr;
    pw_stream *stream = nullptr;
    spa_hook coreListener{};
    spa_hook registryListener{};
    spa_hook streamListener{};
    spa_source *retarget = nullptr;
    int syncSeq = 0;
    bool ready = false; // the registry's first dump is in: the player's route is known
    // the loop thread's own copies, guarded by the loop lock
    PwGraph graph;
    PlayerHint player;
    QString target; // the sink whose monitor the stream captures, empty for the default output
    Spectrum spectrum{kRate};
    bool announced = false;
    Spectrum::Frame posted; // the last frame handed to the GUI
    bool havePosted = false;
    std::atomic<int> buffers{0};

    // nothing the GUI draws would move: same audibility, no beat, every value within kStillEps
    bool unchanged(const Spectrum::Frame &f, bool beat) const {
        return havePosted && !beat && f.audible == posted.audible && std::abs(f.level - posted.level) <= kStillEps &&
               std::abs(f.bass - posted.bass) <= kStillEps && std::abs(f.pulse - posted.pulse) <= kStillEps &&
               closeAll(f.bands, posted.bands) && closeAll(f.light, posted.light) && closeAll(f.fine, posted.fine);
    }

    explicit Stream(AudioLevels *o) : owner(o) {}

    static void onProcess(void *data) {
        auto *s = static_cast<Stream *>(data);
        pw_buffer *b = pw_stream_dequeue_buffer(s->stream);
        if (!b)
            return;
        s->buffers.fetch_add(1, std::memory_order_relaxed);
        const spa_data &d = b->buffer->datas[0];
        if (d.data && d.chunk) {
            const uint32_t offset = std::min(d.chunk->offset, d.maxsize);
            const uint32_t size = std::min(d.chunk->size, d.maxsize - offset);
            const auto *samples = reinterpret_cast<const float *>(static_cast<const uint8_t *>(d.data) + offset);
            // one quantum can complete more than one frame: only the newest is drawn
            Spectrum::Frame last;
            bool have = false;
            bool beat = false; // a beat in any of them still counts
            // HX-UI-Qt's analyzer gets every sample too (lock-free ring; this thread is its one producer)
            if (hxui::AudioAnalyzer *an = s->owner->m_analyzer)
                an->feedPcm(samples, int(size / sizeof(float)), 1, kRate);
            s->spectrum.push(samples, size / sizeof(float), [&](const Spectrum::Frame &f) {
                last = f;
                have = true;
                beat = beat || f.beat;
                if (kFrameLog)
                    qInfo("[audiolog] %lld level %.2f bass %.2f pulse %.2f flux %.2f thr %.2f%s",
                          static_cast<long long>(QDateTime::currentMSecsSinceEpoch() % 100000), f.level, f.bass,
                          f.pulse, f.flux, f.threshold, f.beat ? " BEAT" : "");
            });
            if (have && s->unchanged(last, beat))
                have = false, s->announced = true; // still: nothing to post (#117 row 14)
            else if (have) {
                s->posted = last;
                s->havePosted = true;
            }
            if (have || !s->announced) {
                s->announced = true;
                const QList<qreal> bands = have ? QList<qreal>(last.bands.begin(), last.bands.end()) : QList<qreal>();
                const bool audible = have && last.audible;
                const qreal level = last.level, bass = last.bass;
                const std::array<float, 3> light = last.light;
                const QList<qreal> fine = have ? QList<qreal>(last.fine.begin(), last.fine.end()) : QList<qreal>();
                const qreal pulse = last.pulse;
                QMetaObject::invokeMethod(
                    s->owner,
                    [o = s->owner, bands, level, bass, light, audible, fine, pulse, beat] {
                        const bool moved = o->deliverFine(fine, pulse, beat);
                        o->deliver(bands, level, bass, light, audible, moved);
                    },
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

    static void onGlobal(void *data, uint32_t id, uint32_t, const char *type, uint32_t, const spa_dict *props) {
        auto *s = static_cast<Stream *>(data);
        const auto get = [props](const char *k) {
            const char *v = props ? spa_dict_lookup(props, k) : nullptr;
            return v ? QString::fromUtf8(v) : QString();
        };
        if (qstrcmp(type, PW_TYPE_INTERFACE_Node) == 0)
            s->graph.nodes.insert(id, {get(PW_KEY_MEDIA_CLASS), get(PW_KEY_NODE_NAME), get(PW_KEY_APP_NAME),
                                       get(PW_KEY_CLIENT_ID).toUInt()});
        else if (qstrcmp(type, PW_TYPE_INTERFACE_Client) == 0)
            s->graph.clients.insert(id, {get(PW_KEY_SEC_PID).toLongLong(), get(PW_KEY_APP_NAME)});
        else if (qstrcmp(type, PW_TYPE_INTERFACE_Link) == 0)
            s->graph.links.insert(id, {get(PW_KEY_LINK_OUTPUT_NODE).toUInt(), get(PW_KEY_LINK_INPUT_NODE).toUInt()});
        else
            return;
        s->changed();
    }

    static void onGlobalRemove(void *data, uint32_t id) {
        auto *s = static_cast<Stream *>(data);
        if (s->graph.nodes.remove(id) + s->graph.clients.remove(id) + s->graph.links.remove(id))
            s->changed();
    }

    static void onDone(void *data, uint32_t id, int seq) {
        auto *s = static_cast<Stream *>(data);
        if (id == PW_ID_CORE && seq == s->syncSeq && !s->ready) {
            s->ready = true;
            s->changed();
        }
    }

    void changed() {
        if (ready && retarget)
            pw_loop_signal_event(pw_thread_loop_get_loop(loop), retarget);
    }

    // runs on the loop thread once per batch of graph changes: (re)connect to the monitor of the player's output
    static void onRetarget(void *data, uint64_t) {
        auto *s = static_cast<Stream *>(data);
        const QString sink = routedSink(s->graph, s->player);
        // a player between two links (moving, or a new stream per track) keeps the output it was last heard on
        if (s->stream && (sink == s->target || sink.isEmpty()))
            return;
        const bool first = !s->stream;
        s->target = sink;
        if (!s->connect()) {
            QMetaObject::invokeMethod(s->owner, [o = s->owner] { o->failed(); }, Qt::QueuedConnection);
            return;
        }
        const QByteArray what = sink.isEmpty() ? QByteArrayLiteral("default output") : sink.toUtf8();
        qInfo("[levels] %s monitor of %s (player %s pid %lld)", first ? "listening to" : "output changed: now",
              what.constData(), qPrintable(s->player.name), static_cast<long long>(s->player.pid));
    }

    bool connect() {
        if (stream) {
            spa_hook_remove(&streamListener);
            pw_stream_destroy(stream);
            stream = nullptr;
        }
        static const pw_stream_events events = [] {
            pw_stream_events e{};
            e.version = PW_VERSION_STREAM_EVENTS;
            e.state_changed = &Stream::onState;
            e.process = &Stream::onProcess;
            return e;
        }();
        pw_properties *props = pw_properties_new(PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Capture",
                                                 PW_KEY_STREAM_CAPTURE_SINK, "true", PW_KEY_NODE_PASSIVE, "true",
                                                 PW_KEY_NODE_NAME, "hx-island-levels", PW_KEY_NODE_DESCRIPTION,
                                                 "HX-Island song bars", PW_KEY_APP_NAME, "HX-Island",
                                                 PW_KEY_NODE_LATENCY, "512/48000", nullptr);
        if (!target.isEmpty())
            pw_properties_set(props, PW_KEY_TARGET_OBJECT, target.toUtf8().constData());
        stream = pw_stream_new(core, "hx-island-levels", props);
        if (!stream)
            return false;
        pw_stream_add_listener(stream, &streamListener, &events, this);
        uint8_t buffer[512];
        spa_pod_builder builder = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
        spa_audio_info_raw info{};
        info.format = SPA_AUDIO_FORMAT_F32;
        info.rate = kRate;
        info.channels = 1; // PipeWire mixes the output down for us
        info.position[0] = SPA_AUDIO_CHANNEL_MONO;
        const spa_pod *params[1] = {spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat, &info)};
        return pw_stream_connect(stream, PW_DIRECTION_INPUT, PW_ID_ANY,
                                 pw_stream_flags(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS), params, 1) == 0;
    }

    bool open(const PlayerHint &hint) {
        static const bool inited = [] {
            pw_init(nullptr, nullptr);
            return true;
        }();
        Q_UNUSED(inited);
        static const pw_core_events coreEvents = [] {
            pw_core_events e{};
            e.version = PW_VERSION_CORE_EVENTS;
            e.done = &Stream::onDone;
            return e;
        }();
        static const pw_registry_events registryEvents = [] {
            pw_registry_events e{};
            e.version = PW_VERSION_REGISTRY_EVENTS;
            e.global = &Stream::onGlobal;
            e.global_remove = &Stream::onGlobalRemove;
            return e;
        }();
        loop = pw_thread_loop_new("hx-island-levels", nullptr);
        if (!loop)
            return false;
        player = hint;
        pw_thread_loop_lock(loop);
        context = pw_context_new(pw_thread_loop_get_loop(loop), nullptr, 0);
        core = context ? pw_context_connect(context, nullptr, 0) : nullptr;
        bool ok = core != nullptr;
        if (ok) {
            retarget = pw_loop_add_event(pw_thread_loop_get_loop(loop), &Stream::onRetarget, this);
            pw_core_add_listener(core, &coreListener, &coreEvents, this);
            registry = pw_core_get_registry(core, PW_VERSION_REGISTRY, 0);
            pw_registry_add_listener(registry, &registryListener, &registryEvents, this);
            syncSeq = pw_core_sync(core, PW_ID_CORE, 0);
        }
        pw_thread_loop_unlock(loop);
        return ok && pw_thread_loop_start(loop) == 0;
    }

    void setPlayer(const PlayerHint &hint) {
        pw_thread_loop_lock(loop);
        if (!(player == hint)) {
            player = hint;
            changed();
        }
        pw_thread_loop_unlock(loop);
    }

    ~Stream() {
        if (loop)
            pw_thread_loop_stop(loop);
        if (stream)
            pw_stream_destroy(stream);
        if (registry)
            pw_proxy_destroy(reinterpret_cast<pw_proxy *>(registry));
        if (retarget)
            pw_loop_destroy_source(pw_thread_loop_get_loop(loop), retarget);
        if (core)
            pw_core_disconnect(core);
        if (context)
            pw_context_destroy(context);
        if (loop)
            pw_thread_loop_destroy(loop);
    }
};
#else
struct AudioLevels::Stream {
    explicit Stream(AudioLevels *) {}
    bool open(const PlayerHint &) { return false; }
    void setPlayer(const PlayerHint &) {}
    std::atomic<int> buffers{0};
};
#endif

AudioLevels::AudioLevels(QObject *parent)
    : QObject(parent), m_bands(Spectrum::kBands, 0.0), m_glow(4 * kGlowLayers, 0.0), m_fine(kFineBands, 0.0) {
    m_analyzer = new hxui::AudioAnalyzer(this);
    m_analyzer->setActive(false);
    m_stopTimer.setSingleShot(true);
    m_stopTimer.setInterval(kStopDelayMs);
    connect(&m_stopTimer, &QTimer::timeout, this, &AudioLevels::stop);
}

AudioLevels::~AudioLevels() {
    m_stream.reset(); // the PipeWire thread feeds m_analyzer: stop it first
}

QObject *AudioLevels::analyzer() const {
    return m_analyzer;
}

bool AudioLevels::deliverFine(const QList<qreal> &fine, qreal pulse, bool hit) {
    if (!m_stream)
        return false;
    bool moved = pulse != m_pulse;
    if (!fine.isEmpty() && fine != m_fine) {
        m_fine = fine;
        moved = true;
    }
    m_pulse = pulse;
    if (hit) {
        ++m_beats;
        emit beat();
    }
    return moved;
}

void AudioLevels::request(QObject *viewer, bool on, const QString &source) {
    if (!viewer)
        return;
    if (on) {
        if (!m_viewers.contains(viewer))
            connect(viewer, &QObject::destroyed, this, [this, viewer] {
                m_viewers.remove(viewer);
                sync();
            });
        m_viewers.insert(viewer, source);
        lookUpPlayer(source);
    } else if (m_viewers.remove(viewer)) {
        disconnect(viewer, &QObject::destroyed, this, nullptr);
    }
    sync();
}

// "mpris/<name>" -> the player's pid on the session bus, so the stream follows the output that player plays to
void AudioLevels::lookUpPlayer(const QString &source) {
    const QString name = source.startsWith(QLatin1String("mpris/")) ? source.mid(6) : QString();
    if (name == m_player.name)
        return;
    m_player = {0, name};
    if (m_stream)
        m_stream->setPlayer(m_player);
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (name.isEmpty() || !bus.isConnected())
        return;
    auto *w = new QDBusPendingCallWatcher(
        bus.interface()->asyncCall(QStringLiteral("GetConnectionUnixProcessID"), QStringLiteral("org.mpris.MediaPlayer2.") + name),
        this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, name](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<uint> reply = *call;
        if (reply.isError() || m_player.name != name)
            return;
        m_player.pid = reply.value();
        if (m_stream)
            m_stream->setPlayer(m_player);
    });
}

void AudioLevels::sync() {
    if (m_still)
        return;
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
    if (!s->open(m_player)) {
#ifdef HAS_PIPEWIRE
        qWarning("[levels] no PipeWire: song bars hidden");
#else
        qInfo("[levels] built without PipeWire: song bars hidden");
#endif
        return;
    }
    m_analyzer->clear();
    m_analyzer->setActive(true);
    m_stream = std::move(s);
    emit capturingChanged();
    m_startedAt = m_lastLog = QDateTime::currentMSecsSinceEpoch();
    m_frames = 0;
    qInfo("[levels] start: %d bands", Spectrum::kBands);
}

void AudioLevels::stop() {
    if (!m_stream)
        return;
    const int buffers = m_stream->buffers.load();
    m_stream.reset();
    m_analyzer->setActive(false);
    emit capturingChanged();
    m_fine = QList<qreal>(kFineBands, 0.0);
    m_pulse = 0;
    const double secs = (QDateTime::currentMSecsSinceEpoch() - m_startedAt) / 1000.0;
    // no buffers: the stream never got linked to an output; buffers but no frames: the output was silent
    qInfo("[levels] stop after %.1f s, %d buffers, %d frames drawn", secs, buffers, m_frames);
    m_bands = QList<qreal>(Spectrum::kBands, 0.0);
    emit bandsChanged();
    setFrame(0, 0, {}, true); // fine and pulse were reset too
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

void AudioLevels::showStill(qreal level, qreal bass, const std::array<float, 3> &light) {
    m_still = true;
    m_available = m_audible = true;
    m_bands = {0.55, 0.8, 0.6, 0.4, 0.25};
    m_pulse = 0.8;
    for (int i = 0; i < kFineBands; ++i)
        m_fine[i] = 0.25 + 0.5 * std::abs(std::sin(0.45 * i)) * (1.0 - double(i) / (2 * kFineBands));
    setFrame(level, bass, light, true);
    emit availableChanged();
    emit audibleChanged();
    emit bandsChanged();
}

bool AudioLevels::setFrame(qreal level, qreal bass, const std::array<float, 3> &light, bool force) {
    QList<qreal> glow(4 * kGlowLayers, 0.0);
    const auto layers = ambientLayers(light);
    for (int i = 0; i < kGlowLayers; ++i) {
        glow[4 * i] = layers[i].opacity;
        glow[4 * i + 1] = layers[i].dx;
        glow[4 * i + 2] = layers[i].dy;
        glow[4 * i + 3] = layers[i].grow;
    }
    // the same picture again: no frameChanged, so nothing bound to it re-evaluates (#117 row 14)
    if (!force && level == m_level && bass == m_bass && glow == m_glow)
        return false;
    m_level = level;
    m_bass = bass;
    m_glow = std::move(glow);
    emit frameChanged();
    return true;
}

void AudioLevels::deliver(const QList<qreal> &bands, qreal level, qreal bass, const std::array<float, 3> &light,
                          bool audible, bool fineMoved) {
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
    if (!bands.isEmpty())
        setFrame(level, bass, light, fineMoved); // fine and pulse are read on frameChanged too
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
