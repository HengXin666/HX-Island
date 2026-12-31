// The shelf's list: file references (never copies) as the user dropped them, newest first, and its JSON file
#pragma once

#include <QByteArray>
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

// {"version":1,"items":[{"path":"/home/a/b.png","addedAt":1767100000000}]}; broken JSON and non-absolute paths give
// nothing, repeats keep their first (newest) entry
QList<ShelfItem> parseShelf(const QByteArray &json);
QByteArray serializeShelf(const QList<ShelfItem> &items);

// text/uri-list (RFC 2483): one URL per line, '#' lines are comments, CRLF or LF
QList<QUrl> parseUriList(const QString &text);

// The dropped local files go on top in their dropped order; one already on the shelf moves up instead of repeating.
// Remote URLs are skipped (the shelf keeps references the file manager can show)
QList<ShelfItem> addToShelf(QList<ShelfItem> items, const QList<QUrl> &urls, qint64 now);
QList<ShelfItem> removeFromShelf(QList<ShelfItem> items, const QStringList &paths);

} // namespace island
