// Pure tray conversions, no bus: item addresses, SNI pixmaps to images, GetAll properties into a TrayItem, and a
// dbusmenu layout into the entry list HxUi MenuPopup takes. Unit-tested in tests/tst_tray.cpp
#pragma once

#include <QImage>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>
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

// the ToolTip as plain text: (title, text) with tags and entities removed; text is empty when it only repeats the
// title
QPair<QString, QString> toolTipParts(const SniToolTip &tip);

// whether an item whose GetAll failed with this D-Bus error is gone for good: its owner or object is gone
// (ServiceUnknown, NameHasNoOwner, UnknownObject, UnknownInterface, UnknownMethod, Disconnected) always; no answer
// in time (NoReply, Timeout) only for an item never read, a ghost the watcher still lists
bool dropOnError(const QString &errorName, bool everRead);

// one registered item as dedupe sees it: an app that registers its item twice (a second path, a restarted
// connection that kept the first) shows it twice
struct ItemOwner {
    QString key;
    qint64 pid = 0;
    QString id;
    int order = 0; // registration order, higher is newer
};
// the keys to drop: of the items with the same owning process and the same Id, all but the newest. Items with no
// pid or no Id yet are never duplicates
QStringList staleDuplicates(const QList<ItemOwner> &items);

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

// The island is black: a monochrome dark icon (Breeze-light symbolic icons, black glyph pixmaps) or any icon whose
// name ends in -symbolic is painted white, keeping its alpha. Colour icons come back unchanged
QImage forBlackBackground(const QImage &img, bool symbolic);

// HTML-ish tooltip text to plain text: <br> as a line break, other tags dropped, entities decoded
QString stripMarkup(const QString &text);

} // namespace island::tray
