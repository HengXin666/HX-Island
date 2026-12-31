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
    QString tooltipTitle; // the ToolTip's title, plain text (markup and entities removed)
    QString tooltipText;  // the ToolTip's text under it, plain text, may have several lines
    QString appName; // the owning process's desktop entry Name (app_lookup.h), may be empty
    QString appIcon; // and its Icon: the fallback when the item's own icon cannot be drawn
    QString program; // the owning process's name (its AppImage's name for an AppImage): the last resort but the Id
    qint64 pid = 0;  // the owning process, 0 until the bus answered
    QString menuPath;
    bool itemIsMenu = false;
    int revision = 0; // bumped on every change, so QML reloads the icon
    bool iconDraws = false; // set by TrayModel::upsert: some icon of the item (or its app) draws; else its initial
    QString look;     // fixtures only: "brand:<slug>" or "glyph:<lucide>", drawn by HxUi instead of an image

    bool attention() const { return status == QLatin1String("NeedsAttention"); }
    // what to call it, never empty: its Title, else its ToolTip's title, else its app's desktop entry Name, else
    // its process, else its Id. A Title that only repeats the Id ("hx-pxy-client", "wechat") is no name of its own;
    // the process comes before the Id because Ids are often internal ("chrome_status_icon_1")
    QString name() const {
        const QString t = title.trimmed();
        const bool ownTitle = !t.isEmpty() && t.compare(id.trimmed(), Qt::CaseInsensitive) != 0;
        for (const QString &s : {ownTitle ? t : QString(), tooltipTitle.trimmed(), appName.trimmed(), program.trimmed(),
                                 id.trimmed(), t})
            if (!s.isEmpty())
                return s;
        return QStringLiteral("托盘图标");
    }
    // the letter drawn in a circle for an item with no icon that draws: the name's first character, upper case
    QString initial() const {
        const QString n = name();
        if (n.isEmpty())
            return QStringLiteral("?");
        const int len = n.at(0).isHighSurrogate() && n.size() > 1 ? 2 : 1;
        return n.left(len).toUpper();
    }
    // the hover text, plain: the name, the app it belongs to when the name does not say it, the ToolTip's title
    // when it is not the name, then the ToolTip's lines
    QString hoverText() const {
        QStringList lines;
        auto add = [&lines](const QString &l) {
            const QString s = l.trimmed();
            if (!s.isEmpty() && !lines.contains(s))
                lines << s;
        };
        add(name());
        if (!appName.isEmpty() && !lines.isEmpty() && !lines.first().contains(appName.trimmed(), Qt::CaseInsensitive))
            add(appName);
        add(tooltipTitle);
        for (const QString &l : tooltipText.split(QLatin1Char('\n'), Qt::SkipEmptyParts))
            add(l);
        return lines.join(QLatin1Char('\n'));
    }
};

} // namespace island

Q_DECLARE_METATYPE(island::SniPixmap)
Q_DECLARE_METATYPE(island::SniToolTip)
Q_DECLARE_METATYPE(island::DbusMenuLayout)
