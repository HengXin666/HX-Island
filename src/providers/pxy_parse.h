// hx-pxyd client API shapes the island reads (hx-pxy docs/CLIENT_API.md 1.1, 3.1, 3.3, 3.4.1)
#pragma once

#include <QByteArray>
#include <QString>
#include <optional>

namespace island {

struct PxyInfo {
    bool client = false; // features has "client", or the field is missing (old daemon)
    QString tokenFile;
};

struct PxyStatus {
    QString mode;
    bool systemProxy = false;
    bool tun = false;
    bool tunAvailable = true;
    bool dataplaneRunning = false;
    bool operator==(const PxyStatus &) const = default;
};

struct PxyNode {
    QString group; // first visible select group that is not GLOBAL, same pick as the Qt client
    QString now;
    int delay = 0;
    bool operator==(const PxyNode &) const = default;
};

struct PxyTraffic {
    qint64 up = 0;
    qint64 down = 0;
};

std::optional<PxyInfo> parsePxyInfo(const QByteArray &body);
std::optional<PxyStatus> parsePxyStatus(const QByteArray &body);
std::optional<PxyNode> parsePxyNode(const QByteArray &groups);
std::optional<PxyTraffic> parsePxyTraffic(const QByteArray &body);
// 1234567 -> "1.2 MB/s"
QString formatRate(qint64 bytesPerSec);

} // namespace island
