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
    // UPower always: its charge feeds the resident bar's 电脑电量 even with the power notices off
    auto *power = new UPowerWatch(QDBusConnection::systemBus(), this);
    add(power);
    connect(power, &UPowerWatch::level, this, &OsdProvider::setBattery);
    if (enabled(OsdKind::Bluetooth))
        add(new BluezWatch(QDBusConnection::systemBus(), this));
}

bool OsdProvider::enabled(OsdKind kind) const { return m_cfg.value(osdSetting(kind)).toBool(true); }

QList<Card> OsdProvider::cards() const {
    QList<Card> out;
    if (m_card)
        out.append(*m_card);
    if (m_battery)
        out.append(*m_battery);
    return out;
}

void OsdProvider::setBattery(int percent, bool charging) {
    if (percent < 0) {
        if (!m_battery)
            return;
        m_battery.reset();
        emit cardsChanged();
        return;
    }
    Card c;
    c.id = QStringLiteral("battery");
    c.provider = QStringLiteral("osd");
    c.kind = QStringLiteral("battery");
    c.title = QStringLiteral("电量");
    c.value = QString::number(qBound(0, percent, 100)) + QLatin1Char('%');
    c.progress = qBound(0, percent, 100) / 100.0;
    c.active = charging;
    c.detail = {{QStringLiteral("charging"), charging}};
    m_battery = c;
    emit cardsChanged();
}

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
