// The OSD sources on the user's session: volume (pactl), brightness (KDE ScreenBrightness), lock keys (evdev LEDs),
// the input method (fcitx5). See osd_sources.h
#include "osd_sources.h"
#include "../core/provider.h"

#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDir>
#include <QFileSystemWatcher>
#include <QProcess>
#include <QSocketNotifier>

#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace island {

// ---- volume ----------------------------------------------------------------------------------------------------

PactlVolume::PactlVolume(QString program, QObject *parent) : OsdSource(parent), m_program(std::move(program)) {
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &PactlVolume::subscribe);
    subscribe();
}

PactlVolume::~PactlVolume() {
    for (QProcess *p : {m_sub, m_query})
        if (p) {
            p->disconnect(this);
            p->kill();
            p->waitForFinished(500);
        }
}

void PactlVolume::subscribe() {
    m_sub = new QProcess(this);
    m_sub->setProcessEnvironment(launchEnvironment());
    m_sub->setStandardErrorFile(QProcess::nullDevice());
    connect(m_sub, &QProcess::readyReadStandardOutput, this, [this] {
        m_backoffMs = 2000; // it is talking to a server
        while (m_sub->canReadLine()) {
            switch (parsePactlEvent(m_sub->readLine())) {
            case PaChange::Server: m_needDefault = true; query(); break;
            case PaChange::Sink: query(); break;
            case PaChange::None: break;
            }
        }
    });
    connect(m_sub, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        qInfo("[osd] no %s: volume and mute stay off", qPrintable(m_program));
        m_sub->deleteLater();
        m_sub = nullptr;
    });
    connect(m_sub, &QProcess::finished, this, [this] {
        // the sound server went away (restarted, logged out): come back with a growing pause, never a poll
        m_sub->deleteLater();
        m_sub = nullptr;
        m_needDefault = true;
        m_last = {};
        m_retry.start(m_backoffMs);
        m_backoffMs = qMin(m_backoffMs * 2, 5 * 60 * 1000);
    });
    m_sub->start(m_program, {QStringLiteral("subscribe")});
    m_needDefault = true;
    query(); // the baseline
}

void PactlVolume::run(const QStringList &args, std::function<void(const QByteArray &)> done) {
    m_query = new QProcess(this);
    m_query->setProcessEnvironment(launchEnvironment());
    m_query->setStandardErrorFile(QProcess::nullDevice());
    connect(m_query, &QProcess::finished, this, [this, done = std::move(done)](int code, QProcess::ExitStatus st) {
        const QByteArray out = m_query->readAllStandardOutput();
        m_query->deleteLater();
        m_query = nullptr;
        if (st == QProcess::NormalExit && code == 0)
            done(out);
        else if (m_dirty) {
            m_dirty = false;
            query();
        }
    });
    connect(m_query, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            m_query->deleteLater();
            m_query = nullptr;
        }
    });
    m_query->start(m_program, args);
}

void PactlVolume::query() {
    if (m_query) { // one at a time; a burst of slider steps folds into one more read after this one
        m_dirty = true;
        return;
    }
    m_dirty = false;
    if (m_needDefault) {
        run({QStringLiteral("get-default-sink")}, [this](const QByteArray &out) {
            m_default = QString::fromUtf8(out).trimmed();
            m_needDefault = false;
            query();
        });
        return;
    }
    run({QStringLiteral("--format=json"), QStringLiteral("list"), QStringLiteral("sinks")}, [this](const QByteArray &out) {
        take(m_default, parsePactlSinks(out));
        if (m_dirty)
            query();
    });
}

void PactlVolume::take(const QString &defaultSink, const QList<PaSink> &sinks) {
    for (const PaSink &s : sinks) {
        if (s.name != defaultSink)
            continue;
        const bool same = !m_last.name.isEmpty() && m_last.name == s.name;
        const bool moved = s.percent != m_last.percent || s.mute != m_last.mute;
        m_last = s;
        // another output became the default (headphones plugged in): its level is the new baseline
        if (same && moved)
            emit event({OsdKind::Volume, s.percent, s.mute, s.description, {}});
        return;
    }
}

// ---- brightness ------------------------------------------------------------------------------------------------

namespace {
const QString kBrightService = QStringLiteral("org.kde.ScreenBrightness");
const QString kBrightPath = QStringLiteral("/org/kde/ScreenBrightness");
} // namespace

ScreenBrightness::ScreenBrightness(QDBusConnection bus, QObject *parent) : OsdSource(parent), m_bus(std::move(bus)) {
    m_bus.connect(kBrightService, kBrightPath, kBrightService, QStringLiteral("BrightnessChanged"), this,
                  SLOT(onChanged(QString, int, QString, QString)));
    m_bus.connect(kBrightService, kBrightPath, kBrightService, QStringLiteral("BrightnessRangeChanged"), this,
                  SLOT(onRange(QString, int, int)));
}

void ScreenBrightness::onChanged(const QString &display, int value, const QString &, const QString &) {
    if (m_displays.contains(display)) {
        take(display, value);
        return;
    }
    const bool reading = m_pending.contains(display);
    m_pending.insert(display, value);
    if (reading)
        return;
    auto msg = QDBusMessage::createMethodCall(kBrightService, kBrightPath + QLatin1Char('/') + display,
                                              QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("GetAll"));
    msg << QStringLiteral("org.kde.ScreenBrightness.Display");
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, display](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *call;
        if (reply.isError())
            return void(m_pending.remove(display));
        const QVariantMap p = reply.value();
        m_displays.insert(display, {p.value(QStringLiteral("Label")).toString(),
                                    p.value(QStringLiteral("MaxBrightness")).toInt(), -1});
        take(display, m_pending.take(display));
    });
}

void ScreenBrightness::onRange(const QString &display, int max, int) {
    if (m_displays.contains(display))
        m_displays[display].max = max;
}

void ScreenBrightness::take(const QString &display, int value) {
    Display &d = m_displays[display];
    if (d.max <= 0)
        return;
    const int p = qRound(100.0 * qBound(0, value, d.max) / d.max);
    if (p == d.percent)
        return;
    d.percent = p;
    emit event({OsdKind::Brightness, p, false, d.label, {}});
}

// ---- lock keys -------------------------------------------------------------------------------------------------

namespace {
constexpr int kBits = 8 * sizeof(unsigned long);
bool bit(const unsigned long *bits, int n) { return bits[n / kBits] & (1UL << (n % kBits)); }
} // namespace

LockLeds::LockLeds(QString dir, QObject *parent) : OsdSource(parent), m_dir(std::move(dir)) {
    m_rescan.setSingleShot(true);
    connect(&m_rescan, &QTimer::timeout, this, &LockLeds::scan);
    m_watch = new QFileSystemWatcher({m_dir}, this);
    // a keyboard plugged in: udev gives the node its group a moment after it appears
    connect(m_watch, &QFileSystemWatcher::directoryChanged, this, [this] { m_rescan.start(800); });
    scan();
}

LockLeds::~LockLeds() {
    for (auto it = m_fds.begin(); it != m_fds.end(); ++it)
        ::close(it.key());
}

void LockLeds::scan() {
    const QStringList nodes = QDir(m_dir).entryList({QStringLiteral("event*")}, QDir::System);
    QSet<QString> present(nodes.begin(), nodes.end());
    m_seen.intersect(present); // a node unplugged may come back under the same name
    int denied = 0;
    for (const QString &node : nodes) {
        if (m_seen.contains(node))
            continue;
        const QByteArray path = QFile::encodeName(m_dir + QLatin1Char('/') + node);
        const int fd = ::open(path.constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            if (errno == EACCES)
                ++denied; // not seen: retried on the next plug
            continue;
        }
        m_seen.insert(node);
        unsigned long leds[(LED_CNT + kBits - 1) / kBits] = {};
        bool keep = ::ioctl(fd, EVIOCGBIT(EV_LED, sizeof(leds)), leds) >= 0 && (bit(leds, LED_CAPSL) || bit(leds, LED_NUML));
#ifdef EVIOCSMASK
        if (keep) { // this fd gets LED changes and their SYN_REPORT, never a key press
            unsigned long types[(EV_CNT + kBits - 1) / kBits] = {};
            types[EV_SYN / kBits] |= 1UL << (EV_SYN % kBits);
            types[EV_LED / kBits] |= 1UL << (EV_LED % kBits);
            input_mask mask{0, sizeof(types), reinterpret_cast<quint64>(types)};
            keep = ::ioctl(fd, EVIOCSMASK, &mask) >= 0;
        }
#else
        keep = false; // without the mask the island would read every key press: not doing that
#endif
        unsigned long lit[(LED_CNT + kBits - 1) / kBits] = {};
        if (!keep || ::ioctl(fd, EVIOCGLED(sizeof(lit)), lit) < 0) {
            ::close(fd);
            continue;
        }
        if (m_caps < 0) // the first keyboard's LEDs are the baseline
            m_caps = bit(lit, LED_CAPSL);
        if (m_num < 0)
            m_num = bit(lit, LED_NUML);
        auto *n = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(n, &QSocketNotifier::activated, this, [this, fd] { readable(fd); });
        m_fds.insert(fd, n);
    }
    if (denied && m_fds.isEmpty() && !m_deniedLogged) {
        m_deniedLogged = true;
        qInfo("[osd] %s: no keyboard readable (user not in the input group): caps / num lock stay off", qPrintable(m_dir));
    }
}

void LockLeds::readable(int fd) {
    input_event ev[16];
    for (;;) {
        const ssize_t n = ::read(fd, ev, sizeof(ev));
        if (n < 0 && errno == EAGAIN)
            return;
        if (n <= 0)
            return drop(fd); // unplugged (ENODEV)
        for (size_t i = 0; i < size_t(n) / sizeof(input_event); ++i)
            if (ev[i].type == EV_LED)
                take(ev[i].code, ev[i].value != 0);
    }
}

void LockLeds::drop(int fd) {
    if (auto *n = m_fds.take(fd))
        n->deleteLater();
    ::close(fd);
}

void LockLeds::take(int led, bool lit) {
    int *state = led == LED_CAPSL ? &m_caps : led == LED_NUML ? &m_num : nullptr;
    if (!state || *state == int(lit))
        return;
    const bool first = *state < 0;
    *state = lit;
    if (!first)
        emit event({led == LED_CAPSL ? OsdKind::CapsLock : OsdKind::NumLock, -1, lit, {}, {}});
}

// ---- input method ----------------------------------------------------------------------------------------------

FcitxIm::FcitxIm(QObject *parent) : OsdSource(parent), m_connName(QStringLiteral("hx-island-osd-im")) {
    // CurrentIM goes to the focused app alone, so a plain match never sees it: this connection becomes a monitor
    // for that one signal. Its only hook is set up before it turns into one; a monitor must not send anything after
    auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, m_connName);
    if (!bus.isConnected())
        return;
    const QString iface = QStringLiteral("org.fcitx.Fcitx.InputContext1");
    bus.connect(QString(), QString(), iface, QStringLiteral("CurrentIM"), this, SLOT(onCurrentIM(QString, QString, QString)));
    auto msg = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
                                              QStringLiteral("org.freedesktop.DBus.Monitoring"), QStringLiteral("BecomeMonitor"));
    msg << QStringList{QStringLiteral("type='signal',interface='%1',member='CurrentIM'").arg(iface)} << 0u;
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        if (call->isError())
            qInfo("[osd] cannot watch fcitx5 (%s): input method stays off", qPrintable(call->error().message()));
    });
}

FcitxIm::~FcitxIm() { QDBusConnection::disconnectFromBus(m_connName); }

void FcitxIm::onCurrentIM(const QString &name, const QString &uniqueName, const QString &) { take(name, uniqueName); }

void FcitxIm::take(const QString &name, const QString &uniqueName) {
    if (uniqueName.isEmpty() || uniqueName == m_current)
        return;
    const bool first = m_current.isEmpty();
    m_current = uniqueName;
    if (!first)
        emit event({OsdKind::InputMethod, -1, false, name.isEmpty() ? uniqueName : name, uniqueName});
}

} // namespace island
