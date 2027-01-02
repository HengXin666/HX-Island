// osd provider: system notices as one short-lived card, osd/notice (kind osd): the volume or brightness just set, a
// lock key, the input method switched, mains plugged or pulled, low battery, a Bluetooth device connecting. The
// newest event replaces the card; a single-shot timer takes it away after linger_ms (twice that for power and
// Bluetooth). Idle it holds no card and no running timer. KDE's own OSD is left alone. Each kind can be turned off
// in config.json providers.osd (volume, brightness, locks, input_method, power, bluetooth); its source is then not
// started at all. The sources are in osd_sources.h
//   OsdProvider p(cfg); p.show({OsdKind::Volume, 45, false, "扬声器"}) -> cards() [osd/notice], gone after 1.5 s
#pragma once

#include <QTimer>

#include <optional>

#include "../core/config.h"
#include "../core/provider.h"
#include "osd_event.h"

namespace island {

class OsdProvider : public Provider {
    Q_OBJECT
public:
    // watch false: no sources (tests feed show() directly)
    explicit OsdProvider(const Config &cfg, QObject *parent = nullptr, bool watch = true);

    QString id() const override { return QStringLiteral("osd"); }
    QList<Card> cards() const override;
    void activate(const QString &cardId, const QString &actionId) override;

    bool enabled(OsdKind kind) const;
    void show(const OsdEvent &e);
    // the focused window changed (KWin script SetFrontApps): fcitx reports each window's own input method as focus
    // moves, which is not the user switching it, so an input method change this close to a focus change is dropped
    void focusMoved();
    // the laptop's battery (UPower DisplayDevice) as a standing card `battery` (provider osd, kind battery, progress
    // 0-1, detail.charging) for the resident bar's 电脑电量 (general.show_battery); -1: no battery, no card. It belongs
    // to no page (page_registry.cpp pageOfCard, island.js daozaiIndex) and never drops down over the pill
    void setBattery(int percent, bool charging);

    static constexpr int kFocusQuietMs = 400;

private:
    void start(const Config &cfg);
    void put(const OsdEvent &e);

    QJsonObject m_cfg;
    int m_lingerMs;
    std::optional<Card> m_card;
    std::optional<Card> m_battery;
    QTimer m_linger;
    // an input method change waits this long for a focus change that explains it
    QTimer m_imHold;
    OsdEvent m_imPending;
    qint64 m_focusAt = 0;
};

} // namespace island
