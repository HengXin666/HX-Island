#include "ui/island_config.h"

#include <QSettings>

namespace island {

IslandConfig IslandConfig::load() {
    IslandConfig c;
    QSettings s(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("HXLoLi"), QStringLiteral("hx-island"));
    c.panelThickness = qBound(0, s.value(QStringLiteral("panel/thickness"), c.panelThickness).toInt(), 400);
    c.gap = qBound(-200, s.value(QStringLiteral("island/gap"), c.gap).toInt(), 400);
    c.islandOverlay = s.value(QStringLiteral("island/layer")).toString() == QLatin1String("overlay");
    c.exclusiveZone = s.value(QStringLiteral("island/exclusiveZone"), c.exclusiveZone).toInt() < 0 ? -1 : 0;
    c.theme = s.value(QStringLiteral("theme/mode"), c.theme).toString();
    c.accent = s.value(QStringLiteral("theme/accent"), c.accent).toString();
    c.renderLoop = s.value(QStringLiteral("render/loop"), c.renderLoop).toString();
    c.renderBackend = s.value(QStringLiteral("render/backend"), c.renderBackend).toString();
    c.releaseAfterMs = qMax(0, s.value(QStringLiteral("render/releaseAfterMs"), c.releaseAfterMs).toInt());
    return c;
}

} // namespace island
