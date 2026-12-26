// QtDBus marshalling of the tray structs (SNI a(iiay), (sa(iiay)ss), dbusmenu (ia{sv}av)) and the step that turns a
// raw GetAll / GetLayout reply into plain values tray_parse.h understands
#pragma once

#include <QDBusArgument>
#include <QVariantMap>

#include "tray_types.h"

namespace island {

QDBusArgument &operator<<(QDBusArgument &a, const SniPixmap &p);
const QDBusArgument &operator>>(const QDBusArgument &a, SniPixmap &p);
QDBusArgument &operator<<(QDBusArgument &a, const SniToolTip &t);
const QDBusArgument &operator>>(const QDBusArgument &a, SniToolTip &t);
QDBusArgument &operator<<(QDBusArgument &a, const DbusMenuLayout &l);
const QDBusArgument &operator>>(const QDBusArgument &a, DbusMenuLayout &l);

namespace tray {

// once per process, before the first call that carries these types
void registerDbusTypes();
// GetAll values: IconPixmap / AttentionIconPixmap / OverlayIconPixmap -> SniPixmapList, ToolTip -> SniToolTip,
// Menu (object path) -> QString
QVariantMap normalizeItemProps(const QVariantMap &raw);
// dbusmenu properties: icon-data stays QByteArray, shortcut aas -> "Control+q" (first chord)
QVariantMap normalizeMenuProps(const QVariantMap &raw);
// recursively normalizes every node's properties
void normalizeLayout(DbusMenuLayout &l);

} // namespace tray
} // namespace island
