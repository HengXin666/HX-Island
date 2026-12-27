// voice provider: AF_UNIX SOCK_DGRAM receiver driven by QSocketNotifier, single-shot linger timer
#include "voice_provider.h"
#include "../core/icons.h"

#include <QByteArray>
#include <QFile>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace island {

namespace {
const QString kCardId = QStringLiteral("voice/recording");
}

namespace {
constexpr double kAttack = 0.18;  // 1 - exp(-20 ms / 100 ms): a single click never reaches kStart
constexpr double kRelease = 0.055; // 1 - exp(-20 ms / 350 ms)
constexpr double kStart = 0.25;
constexpr double kStop = 0.10;
constexpr int kStopFrames = 15; // 300 ms
} // namespace

void SpeechMeter::feed(const QByteArray &frames) {
    for (const char b : frames) {
        const double x = static_cast<unsigned char>(b) / 255.0;
        envelope += (x - envelope) * (x > envelope ? kAttack : kRelease);
        if (envelope > kStart) {
            speaking = true;
            quietFrames = 0;
        } else if (speaking && envelope < kStop && ++quietFrames >= kStopFrames) {
            speaking = false;
        }
    }
}

double SpeechMeter::level() const { return speaking ? qBound(0.15, envelope, 1.0) : 0.0; }

VoiceProvider::VoiceProvider(const QString &socketPath, int lingerMs, QObject *parent) : Provider(parent) {
    m_linger.setSingleShot(true);
    m_linger.setInterval(lingerMs);
    connect(&m_linger, &QTimer::timeout, this, &VoiceProvider::stop);
    if (!socketPath.isEmpty())
        bindSocket(socketPath);
}

VoiceProvider::VoiceProvider(const Config &cfg, QObject *parent)
    : VoiceProvider(expandPath(cfg.string(QStringLiteral("voice"), QStringLiteral("socket"))),
                    cfg.integer(QStringLiteral("voice"), QStringLiteral("linger_ms"), 600), parent) {}

VoiceProvider::~VoiceProvider() {
    if (m_fd < 0)
        return;
    ::close(m_fd);
    QFile::remove(m_path);
}

bool VoiceProvider::bindSocket(const QString &path) {
    const QByteArray native = QFile::encodeName(path);
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    if (native.size() >= qsizetype(sizeof(addr.sun_path)))
        return false;
    memcpy(addr.sun_path, native.constData(), size_t(native.size()));
    const int fd = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return false;
    ::unlink(native.constData());
    if (::bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0) {
        ::close(fd);
        return false;
    }
    m_fd = fd;
    m_path = path;
    m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &VoiceProvider::readAll);
    return true;
}

void VoiceProvider::readAll() {
    char buf[512];
    QByteArray frames; // every frame counts: the envelope steps once per 20 ms
    for (;;) {
        const ssize_t n = ::recv(m_fd, buf, sizeof(buf), 0);
        if (n <= 0)
            break;
        frames.append(buf, qsizetype(n));
    }
    if (!frames.isEmpty())
        ingest(frames);
}

void VoiceProvider::ingest(const QByteArray &datagram) {
    const double before = m_meter.level();
    m_meter.feed(datagram);
    m_linger.start();
    if (!m_live) {
        m_live = true;
        m_startedAt = nowMs();
        emit cardsChanged();
        return;
    }
    if (m_meter.level() != before)
        emit levelChanged(kCardId, m_meter.level());
}

void VoiceProvider::stop() {
    if (!m_live)
        return;
    m_live = false;
    m_meter = {};
    emit cardsChanged();
}

QList<Card> VoiceProvider::cards() const {
    if (!m_live)
        return {};
    Card c;
    c.id = kCardId;
    c.provider = id();
    c.kind = QStringLiteral("voice");
    c.title = QStringLiteral("正在说话");
    c.subtitle = QStringLiteral("wxv 语音输入");
    c.icon = icon::voice;
    c.active = true;
    c.urgency = 2;
    c.level = m_meter.level();
    c.updatedAt = m_startedAt;
    return {c};
}

} // namespace island
