// The shelf's list: file references (never copies) as the user dropped them, newest first, and its JSON file
#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace island {

struct ShelfItem {
    QString path; // absolute local path of the file or folder
    qint64 addedAt = 0;

    bool operator==(const ShelfItem &) const = default;
};

// shelf.json: {"version": kShelfVersion, "items": [{"path": "/home/a/b.png", "addedAt": 1767100000000}]};
// non-absolute paths are dropped, repeats keep their first (newest) entry
inline constexpr int kShelfVersion = 1;
inline const QStringList kShelfKeys{QStringLiteral("items")};
QList<ShelfItem> parseShelf(const QJsonObject &doc);
QJsonObject serializeShelf(const QList<ShelfItem> &items);

// text/uri-list (RFC 2483): one URL per line, '#' lines are comments, CRLF or LF
QList<QUrl> parseUriList(const QString &text);

// The dropped local files go on top in their dropped order; one already on the shelf moves up instead of repeating.
// Remote URLs are skipped (the shelf keeps references the file manager can show)
QList<ShelfItem> addToShelf(QList<ShelfItem> items, const QList<QUrl> &urls, qint64 now);
QList<ShelfItem> removeFromShelf(QList<ShelfItem> items, const QStringList &paths);

} // namespace island
