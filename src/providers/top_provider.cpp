// top provider: on expand, CPU from a /proc/stat window and memory from /proc/meminfo; problem count from the `hx-top`
// CLI on PATH, else the newest ~/Apps/HX-Top*.AppImage (at most once a minute)
#include <QTimer>
#include "top_provider.h"
#include "../core/provider.h"
#include "../core/icons.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace island {

namespace {

const QString kCardId = QStringLiteral("top/system");

QByteArray readProc(const char *path) {
    QFile f(QString::fromLatin1(path));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

} // namespace

std::optional<CpuTimes> parseProcStat(const QByteArray &text) {
    for (const auto &line : text.split('\n')) {
        if (!line.startsWith("cpu "))
            continue;
        const auto f = line.simplified().split(' ');
        if (f.size() < 5)
            return std::nullopt;
        CpuTimes t;
        for (qsizetype i = 1; i < f.size(); ++i) {
            const quint64 v = f.at(i).toULongLong();
            t.total += v;
            if (i != 4 && i != 5) // idle, iowait
                t.busy += v;
        }
        return t;
    }
    return std::nullopt;
}

double cpuPercent(const CpuTimes &a, const CpuTimes &b) {
    if (b.total <= a.total || b.busy < a.busy)
        return -1;
    return 100.0 * double(b.busy - a.busy) / double(b.total - a.total);
}

std::optional<std::pair<qint64, qint64>> parseMeminfo(const QByteArray &text) {
    qint64 total = -1, avail = -1;
    for (const auto &line : text.split('\n')) {
        const auto f = line.simplified().split(' ');
        if (f.size() < 2)
            continue;
        if (f.at(0) == "MemTotal:")
            total = f.at(1).toLongLong() * 1024;
        else if (f.at(0) == "MemAvailable:")
            avail = f.at(1).toLongLong() * 1024;
    }
    if (total < 0 || avail < 0)
        return std::nullopt;
    return std::make_pair(total, avail);
}

int parseProblemCount(const QByteArray &json) {
    const auto o = QJsonDocument::fromJson(json).object();
    if (o.value(QLatin1String("schema")).toString() != QLatin1String("hx-top/1") || !o.value(QLatin1String("problems")).isArray())
        return -1;
    return int(o.value(QLatin1String("problems")).toArray().size());
}

QString TopProvider::resolveCommand(const QString &configured) {
    if (!configured.isEmpty())
        return expandPath(configured);
    const QString native = QStandardPaths::findExecutable(QStringLiteral("hx-top"));
    if (!native.isEmpty())
        return native;
    // No native CLI (the owner runs HX-Top as ~/Apps/HX-Top-<ver>-x86_64.AppImage): its `--json` CLI is the same
    // binary and needs no display (HX-Top AGENTS.md src/core); sampled less often (isAppImage) since each run mounts
    // the image
    const QString image = newestMatch(QStringLiteral("~/Apps"), QStringLiteral("HX-Top*.AppImage"));
    return !image.isEmpty() && QFileInfo(image).isExecutable() ? image : QString();
}

bool TopProvider::isAppImage(const QString &command) {
    return command.endsWith(QLatin1String(".AppImage"), Qt::CaseInsensitive);
}

TopProvider::TopProvider(const Config &cfg, QObject *parent) : Provider(parent) {
    m_command = resolveCommand(cfg.string(id(), QStringLiteral("command")));
    m_app = newestMatch(QStringLiteral("~/Apps"), QStringLiteral("HX-Top*.AppImage"));
    m_minGapMs = cfg.integer(id(), QStringLiteral("min_gap_ms"), isAppImage(m_command) ? 60000 : 10000);
}

void TopProvider::setExpanded(bool expanded) {
    if (expanded && !m_proc && nowMs() - m_lastRun >= m_minGapMs)
        sample();
}

void TopProvider::sample() {
    m_lastRun = nowMs();
    m_cpuStart = parseProcStat(readProc("/proc/stat"));
    if (m_command.isEmpty()) {
        // No CLI: CPU over a 500 ms /proc/stat window, memory from /proc/meminfo, no problem count
        m_problems = -1;
        QTimer::singleShot(500, this, [this] { finishSample({}); });
        return;
    }
    m_proc = new QProcess(this);
    m_proc->setProcessEnvironment(launchEnvironment());
    m_proc->setStandardErrorFile(QProcess::nullDevice());
    connect(m_proc, &QProcess::errorOccurred, m_proc, [proc = m_proc.data()](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            proc->deleteLater();
    });
    connect(m_proc, &QProcess::finished, this, [this, proc = m_proc.data()] {
        proc->deleteLater();
        finishSample(proc->readAllStandardOutput());
    });
    m_proc->start(m_command, {QStringLiteral("--json"), QStringLiteral("problems"), QStringLiteral("--sample-ms"),
                              QStringLiteral("1000")});
}

void TopProvider::finishSample(const QByteArray &problemsJson) {
    if (!problemsJson.isEmpty())
        m_problems = parseProblemCount(problemsJson);
    const auto end = parseProcStat(readProc("/proc/stat"));
    if (m_cpuStart && end)
        m_cpu = cpuPercent(*m_cpuStart, *end);
    if (const auto mem = parseMeminfo(readProc("/proc/meminfo"))) {
        m_memTotal = mem->first;
        m_memUsed = mem->first - mem->second;
    }
    m_have = true;
    m_updatedAt = nowMs();
    emit cardsChanged();
}

QList<Card> TopProvider::cards() const {
    if (!m_have)
        return {};
    Card c;
    c.id = kCardId;
    c.provider = id();
    c.kind = QStringLiteral("stat");
    c.title = QStringLiteral("HX-Top");
    c.icon = icon::top;
    c.openApp = m_app;
    c.app = QStringLiteral("hx-top");
    c.updatedAt = m_updatedAt;
    c.value = m_cpu >= 0 ? QStringLiteral("CPU %1%").arg(qRound(m_cpu)) : QStringLiteral("CPU -");
    c.progress = m_cpu >= 0 ? m_cpu / 100.0 : -1.0;
    const double gb = 1024.0 * 1024.0 * 1024.0;
    QStringList parts;
    if (m_memTotal > 0)
        parts << QStringLiteral("内存 %1/%2 GB").arg(m_memUsed / gb, 0, 'f', 1).arg(m_memTotal / gb, 0, 'f', 1);
    if (m_problems >= 0)
        parts << (m_problems == 0 ? QStringLiteral("没有问题") : QStringLiteral("问题 %1").arg(m_problems));
    c.subtitle = parts.join(QStringLiteral(" · "));
    c.urgency = m_problems > 0 ? 1 : 0;
    // the page's two tiles (StatPage): CPU and memory, each a big number and a level bar
    c.detail = QVariantMap{{QStringLiteral("cpu"), m_cpu >= 0 ? qRound(m_cpu) : -1},
                           {QStringLiteral("mem"), m_memTotal > 0 ? qRound(100.0 * double(m_memUsed) / double(m_memTotal)) : -1},
                           {QStringLiteral("memText"), m_memTotal > 0 ? QStringLiteral("%1 / %2 GB").arg(m_memUsed / gb, 0, 'f', 1)
                                                                             .arg(m_memTotal / gb, 0, 'f', 1) : QString()},
                           {QStringLiteral("problems"), m_problems}};
    return {c};
}

} // namespace island
