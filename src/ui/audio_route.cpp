#include "ui/audio_route.h"

#include <QList>

#include <algorithm>

namespace island {

namespace {

// "hxloli_studio", "hxloli-studio", "HXLoLi Studio" -> "hxlolistudio"; "firefox.instance_1_23" -> "firefox"
QString key(const QString &name) {
    QString out;
    for (const QChar c : name.section(QLatin1Char('.'), 0, 0))
        if (c.isLetterOrNumber())
            out.append(c.toLower());
    return out;
}

bool isSink(const PwNode &n) {
    return n.mediaClass == QLatin1String("Audio/Sink") || n.mediaClass == QLatin1String("Audio/Duplex");
}

} // namespace

QString routedSink(const PwGraph &graph, const PlayerHint &player) {
    const QString want = key(player.name);
    auto ids = graph.nodes.keys();
    std::sort(ids.begin(), ids.end());
    // the player's own output streams: by its process first, by its name when the sound comes from a helper process
    QList<quint32> byPid, byName;
    for (const quint32 id : std::as_const(ids)) {
        const PwNode &n = graph.nodes[id];
        if (n.mediaClass != QLatin1String("Stream/Output/Audio"))
            continue;
        const PwClient c = graph.clients.value(n.client);
        if (player.pid > 0 && c.pid == player.pid)
            byPid.append(id);
        else if (!want.isEmpty() && (key(n.appName) == want || key(n.name) == want || key(c.appName) == want))
            byName.append(id);
    }
    for (const auto &streams : {byPid, byName})
        for (const quint32 stream : streams) {
            QString best;
            for (const PwLink &l : graph.links) {
                const auto in = graph.nodes.constFind(l.inNode);
                if (l.outNode == stream && in != graph.nodes.constEnd() && isSink(*in) && (best.isEmpty() || in->name < best))
                    best = in->name;
            }
            if (!best.isEmpty())
                return best;
        }
    return {};
}

} // namespace island
