// Klipper's history as the clip page lists it, the island-side pins and their JSON file
#pragma once

#include <QByteArray>
#include <QDBusMessage>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

class QMimeData;

namespace island {

struct ClipEntry {
    QString key;  // clipKey(text): stable across Klipper reorders, used in actions
    QString text; // the whole text, re-copied as is

    bool operator==(const ClipEntry &) const = default;
};

QString clipKey(const QString &text);
// one line for the list: whitespace runs collapsed, cut at maxChars with an ellipsis
QString clipPreview(const QString &text, int maxChars = 160);
// the start of the text as written for the expanded preview: line breaks kept (at most maxLines), trailing spaces of
// each line and blank lines at both ends dropped, cut at maxChars with an ellipsis
QString clipExcerpt(const QString &text, int maxChars = 600, int maxLines = 12);

// getClipboardHistoryMenu (newest first) -> the newest `limit` texts: no blank ones, no image entries (Klipper names
// them "▨ <w>x<h> ..."), no repeats, none whose key is in `secret`
QList<ClipEntry> parseKlipperHistory(const QStringList &menu, int limit, const QSet<QString> &secret = {});

// a copy a password manager marked (x-kde-passwordManagerHint: secret); Klipper keeps it out of its history too
bool isSecretCopy(const QMimeData *data);

// clip-pins.json: {"version": kPinsVersion, "pins": ["text", ...]}, newest pin first; repeats and blank texts dropped
inline constexpr int kPinsVersion = 1;
inline const QStringList kPinsKeys{QStringLiteral("pins")};
QStringList parsePins(const QJsonObject &doc);
QJsonObject serializePins(const QStringList &pins);

// org.kde.klipper.klipper.setClipboardContents(text) on /klipper
QDBusMessage klipperSetMessage(const QString &text);
QDBusMessage klipperHistoryMessage();

} // namespace island
