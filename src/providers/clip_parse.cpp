#include "clip_parse.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QRegularExpression>

namespace island {

namespace {

const QString kService = QStringLiteral("org.kde.klipper");
const QString kPath = QStringLiteral("/klipper");
const QString kIface = QStringLiteral("org.kde.klipper.klipper");

bool isImageEntry(const QString &text) { return text.startsWith(QStringLiteral("▨ ")); }

} // namespace

QString clipKey(const QString &text) {
    return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
}

QString clipPreview(const QString &text, int maxChars) {
    static const QRegularExpression ws(QStringLiteral("\\s+"));
    QString one = text.left(maxChars * 4).replace(ws, QStringLiteral(" ")).trimmed();
    if (one.size() > maxChars)
        one = one.left(maxChars - 1).trimmed() + QStringLiteral("…");
    return one;
}

QString clipExcerpt(const QString &text, int maxChars, int maxLines) {
    QStringList lines;
    bool cut = false;
    for (const QString &line : text.left(maxChars + 1).split(QLatin1Char('\n'))) {
        if (lines.size() == maxLines) {
            cut = true;
            break;
        }
        QString l = line;
        while (!l.isEmpty() && l.back().isSpace())
            l.chop(1);
        if (!l.isEmpty() || !lines.isEmpty())
            lines.append(l);
    }
    while (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();
    QString out = lines.join(QLatin1Char('\n'));
    if (out.size() > maxChars) {
        out = out.left(maxChars);
        cut = true;
    }
    cut = cut || text.size() > maxChars;
    return cut ? out + QStringLiteral("…") : out;
}

QList<ClipEntry> parseKlipperHistory(const QStringList &menu, int limit, const QSet<QString> &secret) {
    QList<ClipEntry> out;
    QSet<QString> seen;
    for (const QString &text : menu) {
        if (out.size() >= limit)
            break;
        if (text.trimmed().isEmpty() || isImageEntry(text))
            continue;
        const QString key = clipKey(text);
        if (seen.contains(key) || secret.contains(key))
            continue;
        seen.insert(key);
        out.append({key, text});
    }
    return out;
}

bool isSecretCopy(const QMimeData *data) {
    return data && data->data(QStringLiteral("x-kde-passwordManagerHint")) == QByteArrayLiteral("secret");
}

QStringList parsePins(const QByteArray &json) {
    QStringList out;
    for (const QJsonValue &v : QJsonDocument::fromJson(json).object().value(QLatin1String("pins")).toArray()) {
        const QString t = v.toString();
        if (!t.trimmed().isEmpty() && !out.contains(t))
            out.append(t);
    }
    return out;
}

QByteArray serializePins(const QStringList &pins) {
    return QJsonDocument(
               QJsonObject{{QStringLiteral("version"), 1}, {QStringLiteral("pins"), QJsonArray::fromStringList(pins)}})
        .toJson(QJsonDocument::Indented);
}

QDBusMessage klipperSetMessage(const QString &text) {
    QDBusMessage m = QDBusMessage::createMethodCall(kService, kPath, kIface, QStringLiteral("setClipboardContents"));
    m.setArguments({text});
    return m;
}

QDBusMessage klipperHistoryMessage() {
    return QDBusMessage::createMethodCall(kService, kPath, kIface, QStringLiteral("getClipboardHistoryMenu"));
}

} // namespace island
