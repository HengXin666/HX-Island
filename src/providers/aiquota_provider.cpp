// aiquota provider: Claude Code / Codex usage windows from local files, DeepSeek balance on expand (aiquota_provider.h)
#include "aiquota_provider.h"

#include <QDateTime>
#include <algorithm>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QNetworkReply>
#include <QNetworkRequest>

#include "../core/http.h"

namespace island {

namespace {

const QString kCardId = QStringLiteral("aiquota/all");
constexpr qint64 kStatusCap = 1 << 20;     // a statusline JSON is a few KB
constexpr qint64 kTailBytes = 256 * 1024;  // token_count events come every turn, the last one is near the end
constexpr int kCodexFiles = 8;
constexpr int kDebounceMs = 1500;
constexpr qint64 kFetchGapMs = 60000;

QByteArray readHead(const QString &path, qint64 max) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.read(max) : QByteArray();
}

QByteArray readTail(const QString &path, qint64 size, qint64 max) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    if (size > max)
        f.seek(size - max);
    return f.readAll();
}

QString parentOf(const QString &path) { return QFileInfo(path).absolutePath(); }

} // namespace

AiQuotaProvider::AiQuotaProvider(const Config &cfg, QObject *parent) : Provider(parent) {
    for (const auto &v : cfg.section(id()).value(QLatin1String("claude_status_files")).toArray())
        if (!v.toString().isEmpty())
            m_claudeFiles.append(expandPath(v.toString()));
    m_claudeDir = expandPath(cfg.string(id(), QStringLiteral("claude_dir"), QStringLiteral("~/.claude")));
    m_codexDir = expandPath(cfg.string(id(), QStringLiteral("codex_dir"), QStringLiteral("~/.codex")));
    m_alertPct = cfg.integer(id(), QStringLiteral("alert_pct"), 80);
    m_soonMin = cfg.integer(id(), QStringLiteral("soon_min"), 30);
    m_deepseekKeyFile = cfg.string(id(), QStringLiteral("deepseek_key_file"));
    m_deepseekUrl = cfg.string(id(), QStringLiteral("deepseek_url"), QStringLiteral("https://api.deepseek.com/user/balance"));
    if (!m_deepseekKeyFile.isEmpty()) {
        m_deepseek.id = QStringLiteral("deepseek");
        m_deepseek.name = QStringLiteral("DeepSeek");
        m_deepseek.note = QStringLiteral("展开时查询余额");
    }

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(kDebounceMs);
    connect(&m_debounce, &QTimer::timeout, this, &AiQuotaProvider::reload);
    // coalesce: a running Codex appends every turn, a statusline rewrites every message; never restart the wait
    const auto poke = [this] {
        if (!m_debounce.isActive())
            m_debounce.start();
    };
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, poke);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, poke);
    m_clock.setSingleShot(true);
    m_clock.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_clock, &QTimer::timeout, this, &AiQuotaProvider::reload);
    reload();
}

QuotaSource AiQuotaProvider::readClaude() {
    QuotaSource s;
    s.id = QStringLiteral("claude");
    s.name = QStringLiteral("Claude Code");
    bool anyFile = false;
    std::optional<ClaudeStatus> best;
    qint64 bestAt = -1;
    const qint64 now = nowMs();
    for (const auto &path : std::as_const(m_claudeFiles)) {
        const QFileInfo fi(path);
        if (!fi.isFile())
            continue;
        anyFile = true;
        auto st = parseClaudeStatus(readHead(path, kStatusCap), now);
        if (!st)
            continue;
        const qint64 at = st->receivedAt > 0 ? st->receivedAt : fi.lastModified().toMSecsSinceEpoch();
        // a record with windows beats one without, then the newer one wins
        const bool better = !best || (!st->windows.isEmpty() && best->windows.isEmpty())
                            || (st->windows.isEmpty() == best->windows.isEmpty() && at > bestAt);
        if (better) {
            best = st;
            bestAt = at;
        }
    }
    if (!anyFile && !QFileInfo(m_claudeDir).isDir())
        return {};
    if (best) {
        s.windows = best->windows;
        s.model = best->model;
        s.updatedAt = bestAt;
        if (s.windows.isEmpty())
            s.note = best->model.isEmpty() ? QStringLiteral("状态栏里没有额度: 不是官方订阅登录, 或经中转")
                                           : QStringLiteral("状态栏里没有额度: %1 不是官方订阅, 或经中转").arg(best->model);
    } else {
        s.note = QStringLiteral("没有状态栏记录: 让 Claude Code 的 statusLine 把输入存到 claude_status_files");
    }
    return s;
}

QuotaSource AiQuotaProvider::readCodex() {
    const QString sessions = m_codexDir + QStringLiteral("/sessions");
    if (!QFileInfo(m_codexDir).isDir())
        return {};
    QuotaSource s;
    s.id = QStringLiteral("codex");
    s.name = QStringLiteral("Codex");
    const QStringList files = codexRollouts(sessions, kCodexFiles);
    QHash<QString, CodexFile> keep;
    QString newestProvider;
    bool picked = false;
    const qint64 now = nowMs();
    for (qsizetype i = 0; i < files.size(); ++i) {
        const QString &path = files.at(i);
        const QFileInfo fi(path);
        CodexFile cf = m_codexCache.value(path);
        const qint64 mtime = fi.lastModified().toMSecsSinceEpoch();
        if (cf.size != fi.size() || cf.mtime != mtime) {
            cf.size = fi.size();
            cf.mtime = mtime;
            cf.limits = parseCodexRollout(readTail(path, cf.size, kTailBytes), now);
        } else {
            // same bytes, but a reset may have passed since: re-judge against now
            for (auto &w : cf.limits.windows)
                w = makeWindow(w.minutes, w.reset ? -1 : w.used * 100.0, w.resetsAt, now);
        }
        keep.insert(path, cf);
        if (i == 0)
            newestProvider = codexModelProvider(readHead(path, kTailBytes));
        if (picked)
            continue;
        const bool current = std::any_of(cf.limits.windows.cbegin(), cf.limits.windows.cend(),
                                         [](const QuotaWindow &w) { return !w.reset; });
        if (current) {
            s.windows = cf.limits.windows;
            s.plan = cf.limits.plan;
            s.updatedAt = cf.limits.at > 0 ? cf.limits.at : mtime;
            picked = true;
        }
    }
    m_codexCache = keep;
    if (!picked) {
        if (files.isEmpty())
            s.note = QStringLiteral("还没有会话记录");
        else if (!newestProvider.isEmpty() && newestProvider.compare(QLatin1String("openai"), Qt::CaseInsensitive) != 0)
            s.note = QStringLiteral("最近的会话走 %1, 没有官方额度").arg(newestProvider);
        else
            s.note = QStringLiteral("最近的会话里没有未过期的额度记录");
    }
    QStringList paths{sessions};
    if (!files.isEmpty()) {
        // the newest rollout and its day / month / year dirs: a new day, month or year appears in one of them
        const QString day = parentOf(files.first());
        paths << files.first() << day << parentOf(day) << parentOf(parentOf(day));
    }
    m_codexWatch = paths;
    return s;
}

void AiQuotaProvider::reload() {
    m_codexWatch.clear();
    QuotaSource claude = readClaude();
    QuotaSource codex = readCodex();
    QStringList paths = m_codexWatch;
    for (const auto &f : std::as_const(m_claudeFiles)) {
        if (QFileInfo(f).isFile())
            paths << f;
        if (QFileInfo(parentOf(f)).isDir())
            paths << parentOf(f); // the file is often replaced by rename, or not written yet
    }
    rewatch(paths);
    const bool changed = !(claude == m_claude) || !(codex == m_codex);
    m_claude = claude;
    m_codex = codex;
    armClock();
    if (changed)
        emit cardsChanged();
}

void AiQuotaProvider::rewatch(const QStringList &paths) {
    QStringList want;
    for (const auto &p : paths)
        if (!p.isEmpty() && QFileInfo::exists(p) && !want.contains(p))
            want << p;
    QStringList have = m_watcher.files() + m_watcher.directories();
    QStringList drop;
    for (const auto &p : std::as_const(have))
        if (!want.contains(p))
            drop << p;
    if (!drop.isEmpty())
        m_watcher.removePaths(drop);
    QStringList add;
    for (const auto &p : std::as_const(want))
        if (!have.contains(p))
            add << p;
    if (!add.isEmpty())
        m_watcher.addPaths(add);
}

void AiQuotaProvider::armClock() {
    const qint64 now = nowMs();
    const qint64 next = nextQuotaChange(sources(), now, m_soonMin);
    if (next <= 0) {
        m_clock.stop();
        return;
    }
    // a second past the moment, and at most a day ahead (QTimer takes an int)
    m_clock.start(int(qBound<qint64>(1000, next - now + 1000, 24LL * 3600 * 1000)));
}

void AiQuotaProvider::setExpanded(bool expanded) {
    if (expanded && !m_deepseekKeyFile.isEmpty() && !m_reply && nowMs() - m_lastFetch >= kFetchGapMs)
        fetchBalance();
}

void AiQuotaProvider::fetchBalance() {
    m_lastFetch = nowMs();
    const QString key = readTokenFile(m_deepseekKeyFile);
    if (key.isEmpty()) {
        m_deepseek.note = QStringLiteral("读不到 deepseek_key_file");
        m_deepseek.balance.clear();
        emit cardsChanged();
        return;
    }
    if (!m_nam)
        m_nam = new QNetworkAccessManager(this);
    QNetworkRequest req{QUrl(m_deepseekUrl)};
    req.setRawHeader("Authorization", "Bearer " + key.toUtf8());
    req.setRawHeader("Accept", "application/json");
    req.setTransferTimeout(8000);
    m_reply = m_nam->get(req);
    connect(m_reply, &QNetworkReply::finished, this, [this, reply = m_reply.data()] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto parsed = reply->error() == QNetworkReply::NoError ? parseDeepseekBalance(reply->readAll())
                                                                      : std::nullopt;
        if (parsed) {
            m_deepseek = *parsed;
            m_deepseek.updatedAt = nowMs();
        } else {
            // the key never reaches a log: only the status
            m_deepseek.note = status > 0 ? QStringLiteral("查询失败 (HTTP %1)").arg(status) : QStringLiteral("查询失败 (网络)");
        }
        emit cardsChanged();
    });
}

QList<QuotaSource> AiQuotaProvider::sources() const {
    QList<QuotaSource> out;
    for (const auto *s : {&m_claude, &m_codex, &m_deepseek})
        if (!s->id.isEmpty())
            out.append(*s);
    return out;
}

QStringList AiQuotaProvider::watchedPaths() const { return m_watcher.files() + m_watcher.directories(); }

QList<Card> AiQuotaProvider::cards() const {
    const QList<QuotaSource> list = sources();
    if (list.isEmpty())
        return {};
    Card c;
    c.id = kCardId;
    c.provider = id();
    c.kind = QStringLiteral("quota");
    c.title = QStringLiteral("AI 额度");
    c.icon = QStringLiteral("gauge");
    QStringList names;
    QVariantList rows;
    for (const auto &s : list) {
        names << s.name;
        QVariantMap row = s.toVariantMap();
        row.insert(QStringLiteral("alertPct"), m_alertPct); // QuotaPage tints a bar from here up
        rows.append(row);
        c.updatedAt = qMax(c.updatedAt, s.updatedAt);
    }
    c.items = rows;
    c.subtitle = names.join(QStringLiteral(" · "));
    QString who;
    const double used = maxUsed(list, &who);
    c.progress = used;
    // what is left, as the page and 岛仔 say it: "Codex 5 小时剩 14%", "Codex 5 小时已用尽"
    if (used >= 1)
        c.value = QStringLiteral("%1已用尽").arg(who);
    else if (used >= 0)
        c.value = QStringLiteral("%1剩 %2%").arg(who).arg(100 - qRound(used * 100));
    else if (!m_deepseek.balance.isEmpty())
        c.value = QStringLiteral("DeepSeek %1").arg(m_deepseek.balance);
    c.urgency = quotaAlert(list, nowMs(), m_alertPct, m_soonMin) ? 1 : 0;
    c.active = c.urgency > 0;
    return {c};
}

} // namespace island
