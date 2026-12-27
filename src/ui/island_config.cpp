#include "ui/island_config.h"

#include <QSettings>

namespace island {

IslandConfig IslandConfig::load() {
    IslandConfig c;
    QSettings s(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("HXLoLi"), QStringLiteral("hx-island"));
    c.panelThickness = qBound(0, s.value(QStringLiteral("panel/thickness"), c.panelThickness).toInt(), 400);
    c.inPanel = s.value(QStringLiteral("island/placement"), QStringLiteral("panel")).toString() != QLatin1String("below");
    c.gap = qBound(-200, s.value(QStringLiteral("island/gap"), c.gap).toInt(), 400);
    c.islandOverlay = s.value(QStringLiteral("island/layer"), QStringLiteral("overlay")).toString() != QLatin1String("top");
    c.exclusiveZone = s.value(QStringLiteral("island/exclusiveZone"), c.exclusiveZone).toInt() < 0 ? -1 : 0;
    c.theme = s.value(QStringLiteral("theme/mode"), c.theme).toString();
    c.accent = s.value(QStringLiteral("theme/accent"), c.accent).toString();
    c.renderLoop = s.value(QStringLiteral("render/loop"), c.renderLoop).toString();
    c.renderBackend = s.value(QStringLiteral("render/backend"), c.renderBackend).toString();
    c.releaseAfterMs = qMax(0, s.value(QStringLiteral("render/releaseAfterMs"), c.releaseAfterMs).toInt());
    c.allScreens = s.value(QStringLiteral("island/allScreens"), c.allScreens).toBool();
    c.alwaysShowPill = s.value(QStringLiteral("island/alwaysShowPill"), c.alwaysShowPill).toBool();
    c.hoverHoldMs = qBound(0, s.value(QStringLiteral("island/hoverHoldMs"), c.hoverHoldMs).toInt(), 5000);
    c.livelyBars = s.value(QStringLiteral("island/livelyBars"), c.livelyBars).toBool();
    c.trayEnabled = s.value(QStringLiteral("tray/enabled"), c.trayEnabled).toBool();
    // QSettings reads "a,b" as a list and "a" as a string
    const QVariant pinned = s.value(QStringLiteral("tray/pinned"));
    c.trayPinned = pinned.typeId() == QMetaType::QStringList ? pinned.toStringList()
                                                              : pinned.toString().split(u',', Qt::SkipEmptyParts);
    c.trayPinned = c.trayPinned.mid(0, 3);
    return c;
}

} // namespace island
