// osd provider: one card for the newest system notice, gone after its linger (osd_provider.h)
#include "osd_provider.h"

#include "osd_sources.h"

namespace island {

OsdProvider::OsdProvider(const Config &cfg, QObject *parent, bool watch)
    : Provider(parent), m_cfg(cfg.section(QStringLiteral("osd"))),
      m_lingerMs(qMax(200, cfg.integer(QStringLiteral("osd"), QStringLiteral("linger_ms"), 1500))) {
    m_linger.setSingleShot(true);
    connect(&m_linger, &QTimer::timeout, this, [this] {
        m_card.reset();
        emit cardsChanged();
    });
    m_imHold.setSingleShot(true);
    m_imHold.setInterval(kFocusQuietMs);
    connect(&m_imHold, &QTimer::timeout, this, [this] { put(m_imPending); });
    if (watch)
        start(cfg);
}

void OsdProvider::start(const Config &cfg) {
    auto add = [this](OsdSource *s) { connect(s, &OsdSource::event, this, &OsdProvider::show); };
    if (enabled(OsdKind::Volume))
        add(new PactlVolume(expandPath(cfg.string(QStringLiteral("osd"), QStringLiteral("pactl"), QStringLiteral("pactl"))), this));
    if (enabled(OsdKind::Brightness))
        add(new ScreenBrightness(QDBusConnection::sessionBus(), this));
    if (enabled(OsdKind::CapsLock))
        add(new LockLeds(QStringLiteral("/dev/input"), this));
    if (enabled(OsdKind::InputMethod))
        add(new FcitxIm(this));
    if (enabled(OsdKind::Power)) {
        auto *power = new UPowerWatch(QDBusConnection::systemBus(), this);
        add(power);
        connect(power, &UPowerWatch::percentChanged, this, &OsdProvider::batteryChanged);
    }
    if (enabled(OsdKind::Bluetooth))
        add(new BluezWatch(QDBusConnection::systemBus(), this));
}

bool OsdProvider::enabled(OsdKind kind) const { return m_cfg.value(osdSetting(kind)).toBool(true); }

QList<Card> OsdProvider::cards() const { return m_card ? QList<Card>{*m_card} : QList<Card>{}; }

void OsdProvider::activate(const QString &, const QString &) {}

void OsdProvider::show(const OsdEvent &e) {
    if (!enabled(e.kind))
        return;
    if (e.kind != OsdKind::InputMethod)
        return put(e);
    if (nowMs() - m_focusAt < kFocusQuietMs)
        return;
    m_imPending = e;
    m_imHold.start();
}

void OsdProvider::focusMoved() {
    m_focusAt = nowMs();
    m_imHold.stop();
}

void OsdProvider::put(const OsdEvent &e) {
    m_card = osdCard(e, nowMs());
    m_linger.start(osdLingerMs(e.kind, m_lingerMs));
    emit cardsChanged();
}

} // namespace island
