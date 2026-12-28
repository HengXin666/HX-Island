// Tray value types: a StatusNotifierItem as the island keeps it, the SNI icon pixmap and tooltip structs and the
// com.canonical.dbusmenu layout node, as they come off the bus (tray_dbus_types.h marshals them). See docs/tray.md
#pragma once

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace island {

// one entry of an SNI a(iiay): ARGB32 pixels in network byte order
struct SniPixmap {
    int width = 0;
    int height = 0;
    QByteArray bytes;
    bool operator==(const SniPixmap &) const = default;
};
using SniPixmapList = QList<SniPixmap>;

// SNI ToolTip (sa(iiay)ss): icon name, icon pixmaps, title, text (may hold simple HTML)
struct SniToolTip {
    QString iconName;
    SniPixmapList pixmaps;
    QString title;
    QString text;
};

// dbusmenu (ia{sv}av): id, properties, children
struct DbusMenuLayout {
    int id = 0;
    QVariantMap props;
    QList<DbusMenuLayout> children;
};

struct TrayItem {
    QString key;     // stable in this process: "t<N>", one per registered item address
    QString address; // as the watcher lists it: "<bus name><object path>"
    QString service;
    QString path;
    QString id;      // the item's Id property (what Plasma's tray config names it by)
    QString title;
    QString status = QStringLiteral("Active"); // Passive | Active | NeedsAttention
    QString category;
    QString iconName;
    QString attentionIconName;
    QString overlayIconName;
    QString iconThemePath;
    SniPixmapList iconPixmap;
    SniPixmapList attentionPixmap;
    SniPixmapList overlayPixmap; // drawn small over the bottom-right corner (unread badges)
    QString tooltip; // plain text: title, then text without markup
    QString appName; // the owning process's desktop entry Name (app_lookup.h), may be empty
    QString appIcon; // and its Icon: the fallback when the item's own icon cannot be drawn
    QString program; // the owning process's executable name: the last resort for a name
    QString menuPath;
    bool itemIsMenu = false;
    int revision = 0; // bumped on every change, so QML reloads the icon
    QString look;     // fixtures only: "brand:<slug>" or "glyph:<lucide>", drawn by HxUi instead of an image

    bool attention() const { return status == QLatin1String("NeedsAttention"); }
    // what to call it: its title, else its app's name, else its Id, else the program
    QString name() const {
        for (const QString *s : {&title, &appName, &id, &program})
            if (!s->trimmed().isEmpty())
                return s->trimmed();
        return {};
    }
    // the hover text: the name, the app it belongs to when the name does not say it, then the tooltip's own lines
    QString hoverText() const {
        QStringList lines{name()};
        if (!appName.isEmpty() && !lines.first().contains(appName, Qt::CaseInsensitive))
            lines << appName;
        for (const QString &l : tooltip.split(QLatin1Char('\n'), Qt::SkipEmptyParts))
            if (!lines.contains(l.trimmed()))
                lines << l.trimmed();
        return lines.join(QLatin1Char('\n'));
    }
};

} // namespace island

Q_DECLARE_METATYPE(island::SniPixmap)
Q_DECLARE_METATYPE(island::SniToolTip)
Q_DECLARE_METATYPE(island::DbusMenuLayout)
