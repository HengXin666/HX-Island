// Pure tray conversions (tray_parse.h)
#include "tray_parse.h"

#include <QHash>
#include <QRegularExpression>
#include <QStringList>
#include <QtEndian>

namespace island::tray {

QPair<QString, QString> splitAddress(const QString &address) {
    const qsizetype slash = address.indexOf(QLatin1Char('/'));
    if (slash <= 0)
        return {address, QStringLiteral("/StatusNotifierItem")};
    return {address.left(slash), address.mid(slash)};
}

QImage pixmapToImage(const SniPixmap &p) {
    if (p.width <= 0 || p.height <= 0 || p.bytes.size() != qsizetype(p.width) * p.height * 4)
        return {};
    QImage img(p.width, p.height, QImage::Format_ARGB32);
    const auto *src = reinterpret_cast<const uchar *>(p.bytes.constData());
    for (int y = 0; y < p.height; ++y) {
        auto *dst = reinterpret_cast<quint32 *>(img.scanLine(y));
        for (int x = 0; x < p.width; ++x)
            dst[x] = qFromBigEndian<quint32>(src + (qsizetype(y) * p.width + x) * 4);
    }
    return img;
}

const SniPixmap *bestPixmap(const SniPixmapList &list, int size) {
    const SniPixmap *best = nullptr;
    for (const SniPixmap &p : list) {
        if (p.width <= 0 || p.bytes.size() != qsizetype(p.width) * p.height * 4)
            continue;
        if (!best) {
            best = &p;
            continue;
        }
        const bool pBig = p.width >= size, bestBig = best->width >= size;
        if (pBig != bestBig ? pBig : (pBig ? p.width < best->width : p.width > best->width))
            best = &p;
    }
    return best;
}

QImage forBlackBackground(const QImage &src, bool symbolic) {
    if (src.isNull())
        return src;
    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    // look at the visible pixels only: their spread of colour and their brightness
    qint64 seen = 0, lumaSum = 0, colourful = 0;
    for (int y = 0; y < img.height(); ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const QRgb p = line[x];
            if (qAlpha(p) < 48)
                continue;
            ++seen;
            const int r = qRed(p), g = qGreen(p), b = qBlue(p);
            lumaSum += (r * 299 + g * 587 + b * 114) / 1000;
            if (qMax(r, qMax(g, b)) - qMin(r, qMin(g, b)) > 48)
                ++colourful;
        }
    }
    if (seen == 0)
        return src;
    const bool monochrome = colourful * 20 < seen; // under 5 % of the visible pixels carry colour
    // a grey or black glyph (a symbolic icon drawn for a light panel, a dark logo) disappears on the black island:
    // every greyscale icon that is not already near white is drawn white
    const bool white = lumaSum / seen >= 200;
    if (!monochrome || (white && !symbolic))
        return src;
    for (int y = 0; y < img.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x)
            line[x] = qRgba(255, 255, 255, qAlpha(line[x]));
    }
    return img;
}

QString stripMarkup(const QString &text) {
    static const QRegularExpression br(QStringLiteral("<br\\s*/?>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tag(QStringLiteral("<[^>]*>"));
    QString s = text;
    s.replace(br, QStringLiteral("\n"));
    s.remove(tag);
    s.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    s.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    s.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    s.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    s.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    return s.trimmed();
}

QPair<QString, QString> toolTipParts(const SniToolTip &tip) {
    const QString title = stripMarkup(tip.title), text = stripMarkup(tip.text);
    return {title, text == title ? QString() : text};
}

bool dropOnError(const QString &errorName, bool everRead) {
    static const QStringList gone = {
        QStringLiteral("org.freedesktop.DBus.Error.ServiceUnknown"),
        QStringLiteral("org.freedesktop.DBus.Error.NameHasNoOwner"),
        QStringLiteral("org.freedesktop.DBus.Error.UnknownObject"),
        QStringLiteral("org.freedesktop.DBus.Error.UnknownInterface"),
        QStringLiteral("org.freedesktop.DBus.Error.UnknownMethod"),
        QStringLiteral("org.freedesktop.DBus.Error.Disconnected"),
    };
    static const QStringList silent = {
        QStringLiteral("org.freedesktop.DBus.Error.NoReply"),
        QStringLiteral("org.freedesktop.DBus.Error.Timeout"),
        QStringLiteral("org.freedesktop.DBus.Error.TimedOut"),
    };
    if (gone.contains(errorName))
        return true;
    return !everRead && silent.contains(errorName);
}

QStringList staleDuplicates(const QList<ItemOwner> &items) {
    QHash<QString, const ItemOwner *> newest; // "<pid>\n<id>" -> the newest item
    for (const ItemOwner &o : items) {
        if (o.pid <= 0 || o.id.isEmpty())
            continue;
        const QString k = QString::number(o.pid) + QLatin1Char('\n') + o.id;
        const ItemOwner *&n = newest[k];
        if (!n || o.order > n->order)
            n = &o;
    }
    QStringList out;
    for (const ItemOwner &o : items) {
        if (o.pid <= 0 || o.id.isEmpty())
            continue;
        if (newest.value(QString::number(o.pid) + QLatin1Char('\n') + o.id) != &o)
            out << o.key;
    }
    return out;
}

void applyProperties(TrayItem &item, const QVariantMap &props) {
    auto str = [&](const char *key, QString &out) {
        const auto it = props.constFind(QLatin1String(key));
        if (it != props.constEnd())
            out = it->toString();
    };
    str("Id", item.id);
    str("Title", item.title);
    str("Status", item.status);
    str("Category", item.category);
    str("IconName", item.iconName);
    str("AttentionIconName", item.attentionIconName);
    str("OverlayIconName", item.overlayIconName);
    str("IconThemePath", item.iconThemePath);
    if (props.contains(QStringLiteral("Menu")))
        item.menuPath = props.value(QStringLiteral("Menu")).toString();
    if (props.contains(QStringLiteral("ItemIsMenu")))
        item.itemIsMenu = props.value(QStringLiteral("ItemIsMenu")).toBool();
    if (props.contains(QStringLiteral("IconPixmap")))
        item.iconPixmap = props.value(QStringLiteral("IconPixmap")).value<SniPixmapList>();
    if (props.contains(QStringLiteral("AttentionIconPixmap")))
        item.attentionPixmap = props.value(QStringLiteral("AttentionIconPixmap")).value<SniPixmapList>();
    if (props.contains(QStringLiteral("OverlayIconPixmap")))
        item.overlayPixmap = props.value(QStringLiteral("OverlayIconPixmap")).value<SniPixmapList>();
    if (props.contains(QStringLiteral("ToolTip"))) {
        const auto [title, text] = toolTipParts(props.value(QStringLiteral("ToolTip")).value<SniToolTip>());
        item.tooltipTitle = title;
        item.tooltipText = text;
    }
    if (item.status.isEmpty())
        item.status = QStringLiteral("Active");
    if (item.menuPath == QLatin1String("/"))
        item.menuPath.clear(); // "no menu" as some toolkits send it
}

QString prettyShortcut(const QString &chord) {
    QStringList out;
    for (const QString &k : chord.split(QLatin1Char('+'), Qt::SkipEmptyParts)) {
        if (k == QLatin1String("Control"))
            out << QStringLiteral("Ctrl");
        else if (k == QLatin1String("Super"))
            out << QStringLiteral("Meta");
        else if (k.size() == 1)
            out << k.toUpper();
        else
            out << k;
    }
    return out.join(QLatin1Char('+'));
}

namespace {

QVariantMap entryOf(const DbusMenuLayout &node, const IconUrlFn &iconFor) {
    const QVariantMap &p = node.props;
    QVariantMap e;
    e.insert(QStringLiteral("id"), node.id);
    if (p.value(QStringLiteral("type")).toString() == QLatin1String("separator")) {
        e.insert(QStringLiteral("separator"), true);
        return e;
    }
    e.insert(QStringLiteral("label"), p.value(QStringLiteral("label")).toString());
    e.insert(QStringLiteral("enabled"), p.value(QStringLiteral("enabled"), true).toBool());
    const QString toggle = p.value(QStringLiteral("toggle-type")).toString();
    if (toggle == QLatin1String("checkmark") || toggle == QLatin1String("radio")) {
        e.insert(QStringLiteral("toggle"), toggle);
        e.insert(QStringLiteral("checked"), p.value(QStringLiteral("toggle-state")).toInt() == 1);
    }
    const QString shortcut = p.value(QStringLiteral("shortcut")).toString();
    if (!shortcut.isEmpty())
        e.insert(QStringLiteral("shortcut"), prettyShortcut(shortcut));
    if (iconFor) {
        const QString url = iconFor(node.id, p);
        if (!url.isEmpty())
            e.insert(QStringLiteral("iconSource"), url);
    }
    if (p.value(QStringLiteral("children-display")).toString() == QLatin1String("submenu") || !node.children.isEmpty())
        e.insert(QStringLiteral("children"), menuEntries(node, iconFor));
    return e;
}

} // namespace

QVariantList menuEntries(const DbusMenuLayout &root, const IconUrlFn &iconFor) {
    QVariantList out;
    for (const DbusMenuLayout &c : root.children) {
        if (!c.props.value(QStringLiteral("visible"), true).toBool())
            continue;
        const QVariantMap e = entryOf(c, iconFor);
        // no separator first, last or twice in a row
        const bool sep = e.value(QStringLiteral("separator")).toBool();
        if (sep && (out.isEmpty() || out.last().toMap().value(QStringLiteral("separator")).toBool()))
            continue;
        out.append(e);
    }
    while (!out.isEmpty() && out.last().toMap().value(QStringLiteral("separator")).toBool())
        out.removeLast();
    return out;
}

} // namespace island::tray
