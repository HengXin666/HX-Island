// top provider: CPU, memory and HX-Top's problem count, read only when the island expands
#pragma once

#include <QPointer>
#include <QProcess>
#include <optional>

#include "../core/config.h"
#include "../core/provider.h"

namespace island {

struct CpuTimes {
    quint64 busy = 0;
    quint64 total = 0;
};

// First "cpu " line of /proc/stat
std::optional<CpuTimes> parseProcStat(const QByteArray &text);
// Percent busy between two samples, -1 when they cannot be compared
double cpuPercent(const CpuTimes &a, const CpuTimes &b);
// MemTotal and MemAvailable from /proc/meminfo, in bytes
std::optional<std::pair<qint64, qint64>> parseMeminfo(const QByteArray &text);
// Length of "problems" in `hx-top --json problems` output (schema hx-top/1), -1 when unreadable
int parseProblemCount(const QByteArray &json);

class TopProvider : public Provider {
    Q_OBJECT
public:
    TopProvider(const Config &cfg, QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("top"); }
    QList<Card> cards() const override;
    void activate(const QString &, const QString &) override {}
    void setExpanded(bool expanded) override;

    // hx-top from PATH, else the newest ~/Apps/HX-Top*.AppImage
    static QString resolveCommand(const QString &configured);
    // the command is HX-Top's AppImage (sampled at most once a minute, not every 10 s)
    static bool isAppImage(const QString &command);

private:
    void sample();
    void finishSample(const QByteArray &problemsJson);

    QString m_command;
    QString m_app;
    int m_minGapMs = 10000;
    qint64 m_lastRun = 0;
    QPointer<QProcess> m_proc;
    std::optional<CpuTimes> m_cpuStart;
    bool m_have = false;
    double m_cpu = -1;
    qint64 m_memTotal = 0;
    qint64 m_memUsed = 0;
    int m_problems = -1;
    qint64 m_updatedAt = 0;
};

} // namespace island
