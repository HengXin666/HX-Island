// aiquota provider: Claude Code / Codex usage windows from local files, DeepSeek balance on expand (aiquota_provider.h)
#include "aiquota_provider.h"

#include <QDateTime>
#include <algorithm>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPromise>
#include <QThreadPool>

#include "../core/http.h"

namespace island {

namespace {

const QString kCardId = QStringLiteral("aiquota/all");
constexpr qint64 kStatusCap = 1 << 20;     // a statusline JSON is a few KB
constexpr qint64 kTailBytes = 256 * 1024;  // token_count events come every turn, the last one is near the end
constexpr int kCodexFiles = 8;
constexpr int kDebounceMs = 1500;
constexpr qint64 kFetchGapMs = 60000;
constexpr qint64 kCap = 4 << 20;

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

// f() on the thread pool; the future's then(this, ...) brings the result back to the provider's thread (and is
// dropped when the provider is gone). Disk and SQLite reads never run on the GUI thread
template <typename T, typename F>
QFuture<T> offThread(F f) {
    auto promise = std::make_shared<QPromise<T>>();
    QFuture<T> future = promise->future();
    promise->start();
    QThreadPool::globalInstance()->start([promise, f]() mutable {
        promise->addResult(f());
        promise->finish();
    });
    return future;
}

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

    m_local = cfg.boolean(id(), QStringLiteral("local"), true);
    m_magpieDir = expandPath(cfg.string(id(), QStringLiteral("magpie_dir"), QStringLiteral("~/.config/magpie")));
    m_ccSwitchDb = expandPath(cfg.string(id(), QStringLiteral("ccswitch_db"), QStringLiteral("~/.cc-switch/cc-switch.db")));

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
    if (m_local)
        refreshLocal(); // once at startup; then only when the island opens (no background timer: idle stays idle)
}

AiQuotaProvider::LocalScan AiQuotaProvider::scanLocal(const QString &ccSwitchDb, const QString &claudeDir,
                                                     const QString &codexDir, const QString &magpieDir) {
    LocalScan out;
    out.routes = readCcSwitch(ccSwitchDb); // SQLite, up to its 200 ms busy wait: on the pool, never the GUI thread
    const auto claude = claudeRoute(readHead(claudeDir + QStringLiteral("/settings.json"), kCap));
    const auto codex = codexRoute(readHead(codexDir + QStringLiteral("/config.toml"), kCap));
    // the live settings decide where the CLI goes now: CC Switch's current provider may have been switched away
    out.claudeRouted = claude.has_value();
    out.codexRouted = codex.has_value();
    if (claude)
        out.routes << *claude;
    if (codex)
        out.routes << *codex;
    out.magpie = magpieGateway(readHead(magpieDir + QStringLiteral("/gateway.json"), kCap));
    return out;
}

void AiQuotaProvider::applyRoutes(const LocalScan &scan) {
    m_claudeRouted = scan.claudeRouted;
    m_codexRouted = scan.codexRouted;
    const QUrl &magpie = scan.magpie;
    QList<AiRoute> keep;
    for (const auto &r : std::as_const(scan.routes)) {
        if (r.isLoopback() && (r.base.port() == magpie.port() || (magpie.isEmpty() && r.base.port() == 3425)))
            continue; // magpie: its accounts are its own source
        bool dup = false;
        for (auto &k : keep)
            if (k.host() == r.host() && k.key == r.key) {
                dup = true;
                if (r.origin == QLatin1String("CC Switch")) // CC Switch has the name its owner gave it
                    k = r;
            }
        if (!dup)
            keep << r;
    }
    if (!(keep == m_routes)) {
        m_routes = keep;
        m_relays = QList<QuotaSource>(m_routes.size());
    }
}

void AiQuotaProvider::refreshLocal() {
    if (!m_local || m_scanning)
        return;
    m_lastLocal = nowMs();
    m_scanning = true;
    const QString cc = m_ccSwitchDb, claudeDir = m_claudeDir, codexDir = m_codexDir, magpieDir = m_magpieDir;
    offThread<LocalScan>([cc, claudeDir, codexDir, magpieDir] { return scanLocal(cc, claudeDir, codexDir, magpieDir); })
        .then(this, [this](const LocalScan &scan) {
            m_scanning = false;
            applyRoutes(scan);
            fetchMagpie(scan.magpie);
            for (int i = 0; i < m_routes.size(); ++i)
                fetchRelay(i, 0);
            emit cardsChanged();
        });
}

void AiQuotaProvider::setLocal(QList<QuotaSource> magpie) {
    if (magpie == m_magpie)
        return;
    m_magpie = std::move(magpie);
    emit cardsChanged();
}

void AiQuotaProvider::fetchMagpie(const QUrl &gw) {
    const QString iconsDir = m_magpieDir + QStringLiteral("/icons");
    const QString cache = m_magpieDir + QStringLiteral("/quotas.json");
    const auto fromCache = [this, cache, iconsDir] {
        // the cache can be tens of MB: read and parse it on the pool
        const qint64 now = nowMs();
        offThread<QList<QuotaSource>>([cache, iconsDir, now] {
            return QFileInfo(cache).isFile() ? parseMagpieQuotas(readHead(cache, 64 << 20), iconsDir, now)
                                             : QList<QuotaSource>();
        }).then(this, [this](const QList<QuotaSource> &list) { setLocal(list); });
    };
    if (gw.isEmpty()) {
        fromCache();
        return;
    }
    if (!m_localNam)
        m_localNam = makeLocalNam(this);
    QUrl url = gw;
    url.setPath(QStringLiteral("/v1/magpie/quotas"));
    QNetworkRequest req(url);
    req.setRawHeader("Accept", "application/json");
    req.setTransferTimeout(5000);
    QNetworkReply *reply = m_localNam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, iconsDir, fromCache] {
        reply->deleteLater();
        const QByteArray body = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
        const QJsonDocument doc = QJsonDocument::fromJson(body);
        if (doc.isObject() && doc.object().value(QLatin1String("data")).isArray())
            setLocal(parseMagpieQuotas(body, iconsDir, nowMs()));
        else
            fromCache(); // magpie is not running (or an old one without the endpoint): its last cache, marked
    });
}

void AiQuotaProvider::fetchRelay(int index, int step) {
    if (index < 0 || index >= m_routes.size())
        return;
    const AiRoute route = m_routes.at(index);
    QuotaSource base;
    base.id = QStringLiteral("relay:%1:%2").arg(route.app, route.host());
    base.name = route.name;
    base.origin = route.origin;
    base.account = route.host();
    if (route.key.isEmpty()) {
        base.status = QStringLiteral("未配置密钥");
        m_relays[index] = base;
        return;
    }
    if (!m_relayNam)
        m_relayNam = new QNetworkAccessManager(this); // a remote host: the desktop proxy applies
    if (!m_localNam)
        m_localNam = makeLocalNam(this);
    QNetworkAccessManager *nam = route.isLoopback() ? m_localNam : m_relayNam; // a local gateway: never via a proxy
    const QUrl root = relayRoot(route.base);
    const auto get = [nam, route, root](const QString &path) {
        QUrl u = root;
        u.setPath(path);
        QNetworkRequest req(u);
        req.setRawHeader("Authorization", "Bearer " + route.key.toUtf8());
        req.setRawHeader("Accept", "application/json");
        req.setTransferTimeout(8000);
        return nam->get(req);
    };
    const auto fail = [this, index, base](QNetworkReply *r) {
        QuotaSource s = base;
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // the key never reaches a log or a card: only the status
        s.status = status > 0 ? QStringLiteral("中转站无法访问 (HTTP %1)").arg(status) : QStringLiteral("中转站无法访问 (网络)");
        if (status == 404)
            s.status = QStringLiteral("这个中转站没有公开额度接口");
        s.note = s.status;
        // keep the last numbers this run had, marked
        if (index < m_relays.size() && m_relays[index].hasData()) {
            s.windows = m_relays[index].windows;
            s.balance = m_relays[index].balance;
            s.updatedAt = m_relays[index].updatedAt;
        }
        if (index < m_relays.size())
            m_relays[index] = s;
        emit cardsChanged();
    };
    if (step == 0) {
        QNetworkReply *r = get(QStringLiteral("/api/usage/token"));
        connect(r, &QNetworkReply::finished, this, [this, r, index, base, fail] {
            r->deleteLater();
            if (index >= m_relays.size())
                return;
            const auto parsed = r->error() == QNetworkReply::NoError ? parseNewApiTokenUsage(r->readAll()) : std::nullopt;
            if (parsed) {
                QuotaSource s = *parsed;
                s.id = base.id;
                s.name = base.name;
                s.origin = base.origin;
                s.account = base.account;
                s.updatedAt = nowMs();
                m_relays[index] = s;
                emit cardsChanged();
                return;
            }
            const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (status >= 500 || (r->error() != QNetworkReply::NoError && status == 0))
                fail(r); // the relay itself is down: no second try
            else
                fetchRelay(index, 1); // not a new-api: the OpenAI-style billing endpoints
        });
        return;
    }
    QNetworkReply *sub = get(QStringLiteral("/v1/dashboard/billing/subscription"));
    connect(sub, &QNetworkReply::finished, this, [this, sub, index, base, fail, get] {
        sub->deleteLater();
        if (index >= m_relays.size())
            return;
        if (sub->error() != QNetworkReply::NoError) {
            fail(sub);
            return;
        }
        const QByteArray subBody = sub->readAll();
        QNetworkReply *use = get(QStringLiteral("/v1/dashboard/billing/usage"));
        connect(use, &QNetworkReply::finished, this, [this, use, index, base, subBody] {
            use->deleteLater();
            if (index >= m_relays.size())
                return;
            const auto parsed = parseBillingUsage(subBody, use->error() == QNetworkReply::NoError ? use->readAll() : QByteArray());
            QuotaSource s = parsed ? *parsed : base;
            s.id = base.id;
            s.name = base.name;
            s.origin = base.origin;
            s.account = base.account;
            if (parsed)
                s.updatedAt = nowMs();
            else
                s.status = s.note = QStringLiteral("这个中转站没有公开额度接口");
            m_relays[index] = s;
            emit cardsChanged();
        });
    });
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
    if (expanded && m_local && nowMs() - m_lastLocal >= kFetchGapMs)
        refreshLocal();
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
    // an official record with no numbers is not shown when that CLI goes through magpie or a relay: its quota is
    // the local source's
    if (!m_claude.id.isEmpty() && (m_claude.hasData() || !m_claudeRouted))
        out.append(m_claude);
    if (!m_codex.id.isEmpty() && (m_codex.hasData() || !m_codexRouted))
        out.append(m_codex);
    if (!m_deepseek.id.isEmpty())
        out.append(m_deepseek);
    out += m_magpie;
    for (const auto &r : m_relays)
        if (!r.id.isEmpty())
            out.append(r);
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
    else {
        for (const auto &s : list)
            if (!s.balance.isEmpty()) {
                c.value = QStringLiteral("%1 %2").arg(s.name, s.balance);
                break;
            }
    }
    c.urgency = quotaAlert(list, nowMs(), m_alertPct, m_soonMin) ? 1 : 0;
    c.active = c.urgency > 0;
    return {c};
}

} // namespace island
