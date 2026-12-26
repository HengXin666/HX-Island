// hx-pxyd JSON parsing
#include "pxy_parse.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace island {

namespace {

std::optional<QJsonObject> object(const QByteArray &body) {
    const auto doc = QJsonDocument::fromJson(body);
    if (!doc.isObject())
        return std::nullopt;
    return doc.object();
}

} // namespace

std::optional<PxyInfo> parsePxyInfo(const QByteArray &body) {
    const auto o = object(body);
    if (!o)
        return std::nullopt;
    PxyInfo info;
    const auto features = o->value(QLatin1String("features"));
    info.client = !features.isArray() || features.toArray().contains(QStringLiteral("client"));
    info.tokenFile = o->value(QLatin1String("client_token_file")).toString();
    return info;
}

std::optional<PxyStatus> parsePxyStatus(const QByteArray &body) {
    const auto o = object(body);
    if (!o || !o->contains(QLatin1String("systemProxy")))
        return std::nullopt;
    PxyStatus s;
    s.mode = o->value(QLatin1String("mode")).toString();
    s.systemProxy = o->value(QLatin1String("systemProxy")).toObject().value(QLatin1String("enabled")).toBool();
    const auto tun = o->value(QLatin1String("tun")).toObject();
    s.tun = tun.value(QLatin1String("enabled")).toBool();
    s.tunAvailable = tun.value(QLatin1String("available")).toBool(true);
    s.dataplaneRunning = o->value(QLatin1String("dataplane")).toObject().value(QLatin1String("running")).toBool();
    return s;
}

std::optional<PxyNode> parsePxyNode(const QByteArray &groups) {
    const auto doc = QJsonDocument::fromJson(groups);
    if (!doc.isArray())
        return std::nullopt;
    for (const auto &v : doc.array()) {
        const auto g = v.toObject();
        const QString name = g.value(QLatin1String("name")).toString();
        if (g.value(QLatin1String("hidden")).toBool() || g.value(QLatin1String("type")).toString() != QLatin1String("select") ||
            name == QLatin1String("GLOBAL"))
            continue;
        PxyNode n;
        n.group = name;
        n.now = g.value(QLatin1String("now")).toString();
        for (const auto &m : g.value(QLatin1String("all")).toArray()) {
            const auto member = m.toObject();
            if (member.value(QLatin1String("name")).toString() == n.now)
                n.delay = member.value(QLatin1String("delay")).toInt();
        }
        return n;
    }
    return PxyNode{};
}

std::optional<PxyTraffic> parsePxyTraffic(const QByteArray &body) {
    const auto o = object(body);
    if (!o)
        return std::nullopt;
    return PxyTraffic{o->value(QLatin1String("up")).toInteger(), o->value(QLatin1String("down")).toInteger()};
}

QString formatRate(qint64 bytesPerSec) {
    const double v = double(qMax<qint64>(0, bytesPerSec));
    if (v < 1024)
        return QStringLiteral("%1 B/s").arg(qint64(v));
    if (v < 1024 * 1024)
        return QStringLiteral("%1 KB/s").arg(v / 1024, 0, 'f', v < 10 * 1024 ? 1 : 0);
    return QStringLiteral("%1 MB/s").arg(v / (1024 * 1024), 0, 'f', 1);
}

} // namespace island
