// hako provider: CLI JSON contract from HX-Hako docs/cli-json.md, read only on events
#include "hako_provider.h"
#include "../core/provider.h"
#include "../core/icons.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <utility>
#include <QJsonDocument>
#include <QJsonObject>

namespace island {

namespace {

const QString kCardId = QStringLiteral("hako/backup");

QString shortTime(const QString &iso) {
    const auto t = QDateTime::fromString(iso, Qt::ISODate);
    return t.isValid() ? t.toLocalTime().toString(QStringLiteral("MM-dd HH:mm")) : QString();
}

} // namespace

std::optional<HakoStatus> parseHakoStatus(const QByteArray &json) {
    const auto doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return std::nullopt;
    const auto o = doc.object();
    HakoStatus s;
    if (o.contains(QLatin1String("error"))) {
        s.error = o.value(QLatin1String("error")).toString();
        return s;
    }
    const auto lastAuto = o.value(QLatin1String("last_auto")).toObject();
    s.lastAt = lastAuto.value(QLatin1String("at")).toString();
    s.lastResult = lastAuto.value(QLatin1String("result")).toString();
    if (s.lastAt.isEmpty())
        s.lastAt = o.value(QLatin1String("head")).toObject().value(QLatin1String("date")).toString();
    s.newestGood = o.value(QLatin1String("newest_good")).toObject().value(QLatin1String("date")).toString();
    s.paused = o.value(QLatin1String("paused")).toBool();
    s.pausedReason = o.value(QLatin1String("paused_reason")).toString();
    return s;
}

HakoProvider::HakoProvider(const Config &cfg, QObject *parent) : Provider(parent) {
    m_command = expandPath(cfg.string(id(), QStringLiteral("command"), QStringLiteral("~/.local/bin/hako")));
    m_stateDir = expandPath(cfg.string(id(), QStringLiteral("state_dir"), QStringLiteral("$XDG_STATE_HOME/hako")));
    m_app = cfg.string(id(), QStringLiteral("app"), QStringLiteral("~/Apps/HX-Hako.AppImage"));
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(500);
    connect(&m_debounce, &QTimer::timeout, this, &HakoProvider::refresh);
    // Writes made while our own status read runs (cache files) must not start another read
    auto changed = [this] {
        if (m_status || nowMs() < m_quietUntil)
            return rewatch();
        m_debounce.start();
    };
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, changed);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, changed);
    rewatch();
    QTimer::singleShot(0, this, &HakoProvider::refresh);
}

void HakoProvider::rewatch() {
    // Atomic renames drop file watches, so they are re-added after every read
    QStringList paths{m_stateDir};
    for (const auto &name : {QStringLiteral("state.json"), QStringLiteral("history.json")})
        paths << m_stateDir + QLatin1Char('/') + name;
    QStringList missing;
    for (const auto &p : paths)
        if (!m_watcher.files().contains(p) && !m_watcher.directories().contains(p) && QFileInfo::exists(p))
            missing << p;
    if (!missing.isEmpty())
        m_watcher.addPaths(missing);
}

QProcess *HakoProvider::run(const QStringList &args) {
    auto *proc = new QProcess(this);
    proc->setProcessEnvironment(launchEnvironment());
    proc->setStandardErrorFile(QProcess::nullDevice());
    connect(proc, &QProcess::finished, proc, &QObject::deleteLater);
    connect(proc, &QProcess::errorOccurred, proc, [proc](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            proc->deleteLater();
    });
    proc->start(m_command, args);
    return proc;
}

void HakoProvider::refresh() {
    if (m_status) {
        m_again = true;
        return;
    }
    m_status = run({QStringLiteral("status"), QStringLiteral("--json")});
    // the CLI is gone (uninstalled, moved): no card, rather than the last status forever (#117 row 17)
    connect(m_status, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            statusGone();
    });
    connect(m_status, &QProcess::finished, this, [this, proc = m_status.data()] {
        const auto parsed = parseHakoStatus(proc->readAllStandardOutput());
        rewatch();
        if (!parsed) {
            statusGone(); // no JSON at all: crashed or not the hako CLI
        } else if (!m_last || !(*m_last == *parsed)) {
            m_last = parsed;
            m_updatedAt = nowMs();
            emit cardsChanged();
        }
        m_status = nullptr;
        m_quietUntil = nowMs() + 2000;
        if (std::exchange(m_again, false))
            refresh();
    });
}

void HakoProvider::statusGone() {
    m_status = nullptr;
    if (!m_last)
        return;
    m_last.reset();
    m_updatedAt = nowMs();
    emit cardsChanged();
}

void HakoProvider::setExpanded(bool expanded) {
    if (expanded)
        refresh();
}

void HakoProvider::capture() {
    if (m_capture)
        return;
    m_captureError.clear();
    m_capture = run({QStringLiteral("capture"), QStringLiteral("--json")});
    connect(m_capture, &QProcess::finished, this, [this, proc = m_capture.data()](int code) {
        const auto o = QJsonDocument::fromJson(proc->readAllStandardOutput()).object();
        if (code != 0 || o.contains(QLatin1String("error")))
            m_captureError = o.value(QLatin1String("error")).toString(QStringLiteral("备份失败 (%1)").arg(code));
        m_capture = nullptr;
        m_updatedAt = nowMs();
        emit cardsChanged();
        refresh();
    });
    emit cardsChanged();
}

void HakoProvider::activate(const QString &cardId, const QString &actionId) {
    if (cardId == kCardId && actionId == QLatin1String("backup-now"))
        capture();
}

QList<Card> HakoProvider::cards() const {
    if (!m_last)
        return {};
    const HakoStatus &s = *m_last;
    Card c;
    c.id = kCardId;
    c.provider = id();
    c.kind = QStringLiteral("stat");
    c.title = QStringLiteral("Hako 备份");
    c.icon = icon::hako;
    c.openApp = m_app;
    c.app = QStringLiteral("hx-hako");
    c.updatedAt = m_updatedAt;
    const QString last = shortTime(s.lastAt);
    c.value = last.isEmpty() ? QStringLiteral("没有备份") : QStringLiteral("上次 ") + last;
    QStringList parts;
    if (!s.error.isEmpty())
        parts << s.error;
    if (!s.newestGood.isEmpty())
        parts << QStringLiteral("good ") + shortTime(s.newestGood);
    if (s.paused)
        parts << (s.pausedReason.isEmpty() ? QStringLiteral("已暂停") : QStringLiteral("已暂停: ") + s.pausedReason);
    if (s.lastResult == QLatin1String("failed"))
        parts << QStringLiteral("上次自动备份失败");
    if (!m_captureError.isEmpty())
        parts << m_captureError;
    c.subtitle = parts.join(QStringLiteral(" · "));
    c.urgency = s.paused || s.lastResult == QLatin1String("failed") || !m_captureError.isEmpty() ? 2 : 0;
    c.active = bool(m_capture);
    if (m_capture) {
        c.subtitle = QStringLiteral("备份中…");
        c.actions = {};
    } else {
        c.actions = {{QStringLiteral("backup-now"), QStringLiteral("立即备份"), QStringLiteral("upload"),
                      QStringLiteral("primary")}};
    }
    return {c};
}

} // namespace island
