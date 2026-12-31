#include "shelf_store.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace island {

namespace {

QString cleanLocal(const QString &path) {
    if (path.isEmpty() || !QDir::isAbsolutePath(path))
        return {};
    QString p = QDir::cleanPath(path);
    return p;
}

} // namespace

QList<ShelfItem> parseShelf(const QByteArray &json) {
    QList<ShelfItem> out;
    QSet<QString> seen;
    const QJsonArray arr = QJsonDocument::fromJson(json).object().value(QLatin1String("items")).toArray();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        const QString path = cleanLocal(o.value(QLatin1String("path")).toString());
        if (path.isEmpty() || seen.contains(path))
            continue;
        seen.insert(path);
        out.append({path, o.value(QLatin1String("addedAt")).toInteger(0)});
    }
    return out;
}

QByteArray serializeShelf(const QList<ShelfItem> &items) {
    QJsonArray arr;
    for (const ShelfItem &i : items)
        arr.append(QJsonObject{{QStringLiteral("path"), i.path}, {QStringLiteral("addedAt"), double(i.addedAt)}});
    return QJsonDocument(QJsonObject{{QStringLiteral("version"), 1}, {QStringLiteral("items"), arr}})
        .toJson(QJsonDocument::Indented);
}

QList<QUrl> parseUriList(const QString &text) {
    QList<QUrl> out;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        const QUrl url(line);
        if (url.isValid())
            out.append(url);
    }
    return out;
}

QList<ShelfItem> addToShelf(QList<ShelfItem> items, const QList<QUrl> &urls, qint64 now) {
    QList<ShelfItem> added;
    QSet<QString> seen;
    for (const QUrl &u : urls) {
        if (!u.isLocalFile())
            continue;
        const QString path = cleanLocal(u.toLocalFile());
        if (path.isEmpty() || seen.contains(path))
            continue;
        seen.insert(path);
        added.append({path, now});
    }
    items.removeIf([&](const ShelfItem &i) { return seen.contains(i.path); });
    return added + items;
}

QList<ShelfItem> removeFromShelf(QList<ShelfItem> items, const QStringList &paths) {
    const QSet<QString> gone(paths.begin(), paths.end());
    items.removeIf([&](const ShelfItem &i) { return gone.contains(i.path); });
    return items;
}

} // namespace island
