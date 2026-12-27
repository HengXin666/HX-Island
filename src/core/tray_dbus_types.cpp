// QtDBus marshalling of the tray structs (tray_dbus_types.h)
#include "tray_dbus_types.h"

#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QStringList>

namespace island {

QDBusArgument &operator<<(QDBusArgument &a, const SniPixmap &p) {
    a.beginStructure();
    a << p.width << p.height << p.bytes;
    a.endStructure();
    return a;
}

const QDBusArgument &operator>>(const QDBusArgument &a, SniPixmap &p) {
    a.beginStructure();
    a >> p.width >> p.height >> p.bytes;
    a.endStructure();
    return a;
}

QDBusArgument &operator<<(QDBusArgument &a, const SniToolTip &t) {
    a.beginStructure();
    a << t.iconName << t.pixmaps << t.title << t.text;
    a.endStructure();
    return a;
}

const QDBusArgument &operator>>(const QDBusArgument &a, SniToolTip &t) {
    a.beginStructure();
    a >> t.iconName >> t.pixmaps >> t.title >> t.text;
    a.endStructure();
    return a;
}

QDBusArgument &operator<<(QDBusArgument &a, const DbusMenuLayout &l) {
    a.beginStructure();
    a << l.id << l.props;
    a.beginArray(qMetaTypeId<QDBusVariant>());
    for (const DbusMenuLayout &c : l.children)
        a << QDBusVariant(QVariant::fromValue(c));
    a.endArray();
    a.endStructure();
    return a;
}

const QDBusArgument &operator>>(const QDBusArgument &a, DbusMenuLayout &l) {
    a.beginStructure();
    a >> l.id >> l.props;
    a.beginArray();
    l.children.clear();
    while (!a.atEnd()) {
        QDBusVariant v;
        a >> v;
        const QVariant inner = v.variant();
        DbusMenuLayout child;
        if (inner.canConvert<QDBusArgument>())
            inner.value<QDBusArgument>() >> child;
        else
            child = inner.value<DbusMenuLayout>();
        l.children.append(child);
    }
    a.endArray();
    a.endStructure();
    return a;
}

namespace tray {

void registerDbusTypes() {
    static bool done = false;
    if (done)
        return;
    done = true;
    qDBusRegisterMetaType<SniPixmap>();
    qDBusRegisterMetaType<SniPixmapList>();
    qDBusRegisterMetaType<SniToolTip>();
    qDBusRegisterMetaType<DbusMenuLayout>();
}

namespace {

template <typename T> T demarshal(const QVariant &v) {
    if (v.canConvert<QDBusArgument>()) {
        T out;
        v.value<QDBusArgument>() >> out;
        return out;
    }
    return v.value<T>();
}

QString firstChord(const QVariant &v) {
    if (v.userType() == QMetaType::QString)
        return v.toString();
    QList<QStringList> chords;
    if (v.canConvert<QDBusArgument>()) {
        const QDBusArgument a = v.value<QDBusArgument>();
        a.beginArray();
        while (!a.atEnd()) {
            QStringList c;
            a >> c;
            chords << c;
        }
        a.endArray();
    }
    return chords.isEmpty() ? QString() : chords.first().join(QLatin1Char('+'));
}

} // namespace

QVariantMap normalizeItemProps(const QVariantMap &raw) {
    QVariantMap out = raw;
    for (const char *k : {"IconPixmap", "AttentionIconPixmap", "OverlayIconPixmap"}) {
        const QString key = QLatin1String(k);
        if (raw.contains(key))
            out.insert(key, QVariant::fromValue(demarshal<SniPixmapList>(raw.value(key))));
    }
    if (raw.contains(QStringLiteral("ToolTip")))
        out.insert(QStringLiteral("ToolTip"), QVariant::fromValue(demarshal<SniToolTip>(raw.value(QStringLiteral("ToolTip")))));
    const QVariant menu = raw.value(QStringLiteral("Menu"));
    if (menu.canConvert<QDBusObjectPath>() && menu.userType() == qMetaTypeId<QDBusObjectPath>())
        out.insert(QStringLiteral("Menu"), menu.value<QDBusObjectPath>().path());
    return out;
}

QVariantMap normalizeMenuProps(const QVariantMap &raw) {
    QVariantMap out = raw;
    if (raw.contains(QStringLiteral("shortcut")))
        out.insert(QStringLiteral("shortcut"), firstChord(raw.value(QStringLiteral("shortcut"))));
    if (raw.contains(QStringLiteral("icon-data")))
        out.insert(QStringLiteral("icon-data"), raw.value(QStringLiteral("icon-data")).toByteArray());
    return out;
}

void normalizeLayout(DbusMenuLayout &l) {
    l.props = normalizeMenuProps(l.props);
    for (DbusMenuLayout &c : l.children)
        normalizeLayout(c);
}

} // namespace tray
} // namespace island
