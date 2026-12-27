// audio_route: which output a player's sound comes out of, read off PipeWire's graph (nodes, their clients, links),
// so the song bars listen to that output's monitor and not just the default one (a player can pin its own output).
//   routedSink(graph, {pid, "hxloli_studio"}) -> "alsa_output.pci-0000_01_00.1.hdmi-stereo", "" when not found
#pragma once

#include <QHash>
#include <QString>

namespace island {

struct PwNode {
    QString mediaClass; // Stream/Output/Audio, Audio/Sink, ...
    QString name;       // node.name
    QString appName;    // application.name
    quint32 client = 0; // client.id
};

struct PwClient {
    qint64 pid = 0;  // pipewire.sec.pid: the process on the other end of the socket
    QString appName; // application.name
};

struct PwLink {
    quint32 outNode = 0;
    quint32 inNode = 0;
};

struct PwGraph {
    QHash<quint32, PwNode> nodes;
    QHash<quint32, PwClient> clients;
    QHash<quint32, PwLink> links;
};

// The player as MPRIS knows it: the D-Bus peer's pid and the bus name's own part (org.mpris.MediaPlayer2.<name>)
struct PlayerHint {
    qint64 pid = 0;
    QString name;
    bool operator==(const PlayerHint &) const = default;
};

// node.name of the sink the player's output stream is linked to; empty when the player has no linked stream
QString routedSink(const PwGraph &graph, const PlayerHint &player);

} // namespace island
