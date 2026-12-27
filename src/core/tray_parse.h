// Pure tray conversions, no bus: item addresses, SNI pixmaps to images, GetAll properties into a TrayItem, and a
// dbusmenu layout into the entry list HxUi MenuPopup takes. Unit-tested in tests/tst_tray.cpp
#pragma once

#include <QImage>
#include <QPair>
#include <QString>
#include <QVariantList>

#include <functional>

#include "tray_types.h"

namespace island::tray {

// "org.kde.StatusNotifierItem-12-1/StatusNotifierItem" or ":1.45/org/ayatana/NotificationItem/x" -> (service, path);
// an address without a path gets "/StatusNotifierItem"
QPair<QString, QString> splitAddress(const QString &address);

// ARGB32 network byte order -> QImage (Format_ARGB32); null on a size mismatch
QImage pixmapToImage(const SniPixmap &p);
// the smallest pixmap at least size wide, else the largest; nullptr when none is usable
const SniPixmap *bestPixmap(const SniPixmapList &list, int size);

// "Title\ntext" with tags and entities of the text removed
QString toolTipText(const SniToolTip &tip);

// Applies a GetAll(org.kde.StatusNotifierItem) map whose IconPixmap / AttentionIconPixmap hold SniPixmapList and
// ToolTip holds SniToolTip (tray_dbus_types normalizes them); keys missing from the map keep their values
void applyProperties(TrayItem &item, const QVariantMap &props);

// dbusmenu shortcut [["Control", "q"]] (already joined per chord by the bus layer: "Control+q") -> "Ctrl+Q"
QString prettyShortcut(const QString &chord);

// The children of a GetLayout root as MenuPopup entries: { id, label, enabled, separator, toggle, checked,
// shortcut, iconSource, children }. Invisible entries are dropped; an entry with children-display "submenu" or
// any children gets a children list (possibly empty until AboutToShow). iconFor(id, props) gives iconSource
using IconUrlFn = std::function<QString(int id, const QVariantMap &props)>;
QVariantList menuEntries(const DbusMenuLayout &root, const IconUrlFn &iconFor = {});

// HTML-ish tooltip text to plain text
// The island is black: a monochrome dark icon (Breeze-light symbolic icons, black glyph pixmaps) or any icon whose
// name ends in -symbolic is painted white, keeping its alpha. Colour icons come back unchanged
QImage forBlackBackground(const QImage &img, bool symbolic);

QString stripMarkup(const QString &text);

} // namespace island::tray
