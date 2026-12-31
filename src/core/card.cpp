// Card <-> QVariantMap / JSON conversion
#include "card.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QVariantList>

namespace island {

QVariantMap Action::toVariantMap() const {
    return {{QStringLiteral("id"), id},
            {QStringLiteral("label"), label},
            {QStringLiteral("icon"), icon},
            {QStringLiteral("style"), style}};
}

Action Action::fromJson(const QJsonObject &o) {
    Action a;
    a.id = o.value(QLatin1String("id")).toString();
    a.label = o.value(QLatin1String("label")).toString(a.id);
    a.icon = o.value(QLatin1String("icon")).toString();
    a.style = o.value(QLatin1String("style")).toString(QStringLiteral("plain"));
    return a;
}

QVariantMap Card::toVariantMap() const {
    QVariantList acts;
    for (const auto &a : actions)
        acts.append(a.toVariantMap());
    return {{QStringLiteral("id"), id},
            {QStringLiteral("cardId"), id},
            {QStringLiteral("provider"), provider},
            {QStringLiteral("kind"), kind},
            {QStringLiteral("title"), title},
            {QStringLiteral("subtitle"), subtitle},
            {QStringLiteral("icon"), icon},
            {QStringLiteral("value"), value},
            {QStringLiteral("progress"), progress},
            {QStringLiteral("active"), active},
            {QStringLiteral("urgency"), urgency},
            {QStringLiteral("level"), level},
            {QStringLiteral("actions"), acts},
            {QStringLiteral("openApp"), openApp},
            {QStringLiteral("app"), app},
            {QStringLiteral("pid"), pid},
            {QStringLiteral("updatedAt"), updatedAt},
            {QStringLiteral("positionMs"), positionMs},
            {QStringLiteral("durationMs"), durationMs},
            {QStringLiteral("rate"), rate},
            {QStringLiteral("positionAt"), positionAt},
            {QStringLiteral("input"), input},
            {QStringLiteral("requester"), requester},
            {QStringLiteral("detail"), detail},
            {QStringLiteral("items"), items}};
}

Card Card::fromJson(const QJsonObject &o) {
    Card c;
    c.id = o.value(QLatin1String("id")).toString();
    c.provider = o.value(QLatin1String("provider")).toString();
    c.kind = o.value(QLatin1String("kind")).toString(QStringLiteral("stat"));
    c.title = o.value(QLatin1String("title")).toString();
    c.subtitle = o.value(QLatin1String("subtitle")).toString();
    c.icon = o.value(QLatin1String("icon")).toString();
    c.value = o.value(QLatin1String("value")).toString();
    c.progress = o.value(QLatin1String("progress")).toDouble(-1.0);
    c.active = o.value(QLatin1String("active")).toBool();
    c.urgency = qBound(0, o.value(QLatin1String("urgency")).toInt(1), 3);
    c.level = qBound(0.0, o.value(QLatin1String("level")).toDouble(), 1.0);
    for (const auto &v : o.value(QLatin1String("actions")).toArray()) {
        Action a = Action::fromJson(v.toObject());
        if (!a.id.isEmpty())
            c.actions.append(a);
    }
    c.openApp = o.value(QLatin1String("openApp")).toString();
    c.app = o.value(QLatin1String("app")).toString();
    c.pid = o.value(QLatin1String("pid")).toInteger(0);
    c.updatedAt = o.value(QLatin1String("updatedAt")).toInteger(0);
    c.positionMs = o.value(QLatin1String("positionMs")).toInteger(-1);
    c.durationMs = o.value(QLatin1String("durationMs")).toInteger(-1);
    c.rate = o.value(QLatin1String("rate")).toDouble(0.0);
    c.positionAt = o.value(QLatin1String("positionAt")).toInteger(0);
    c.items = o.value(QLatin1String("items")).toArray().toVariantList();
    if (c.kind == QLatin1String("approval")) {
        c.input = o.value(QLatin1String("input")).toObject().toVariantMap();
        c.requester = o.value(QLatin1String("requester")).toObject().toVariantMap();
    }
    c.detail = o.value(QLatin1String("detail")).toObject().toVariantMap();
    c.items = o.value(QLatin1String("items")).toArray().toVariantList();
    return c;
}

QList<Card> cardsFromJson(const QByteArray &json, QString *error) {
    QJsonParseError err{};
    const auto doc = QJsonDocument::fromJson(json, &err);
    QList<Card> out;
    if (err.error != QJsonParseError::NoError || !doc.isArray()) {
        if (error)
            *error = err.error != QJsonParseError::NoError ? err.errorString() : QStringLiteral("not an array");
        return out;
    }
    for (const auto &v : doc.array()) {
        if (!v.isObject())
            continue;
        Card c = Card::fromJson(v.toObject());
        if (!c.id.isEmpty())
            out.append(c);
    }
    return out;
}

qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

} // namespace island
