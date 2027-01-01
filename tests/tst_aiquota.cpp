// AI quota: Claude Code statusline and Codex rollout files parsed into windows, the card the provider builds from
// them, the pill rule, and that a file change (not a timer) wakes the provider. Fixtures: tests/fixtures/aiquota
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>

#include <sqlite3.h>

#include "core/config.h"
#include "providers/aiquota_local.h"
#include "providers/aiquota_parse.h"
#include "providers/aiquota_provider.h"

using namespace island;

namespace {

QByteArray fixture(const char *name) {
    QFile f(QStringLiteral(AIQUOTA_FIXTURES "/") + QLatin1String(name));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void writeFile(const QString &path, const QByteArray &bytes) {
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(bytes);
}

// a statusline record whose windows reset relative to now
QByteArray claudeStatus(double fivePct, qint64 fiveResetSec, double weekPct) {
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    return QStringLiteral(R"({"session_id":"s","model":{"id":"claude-opus-4-1","display_name":"Opus 4.1"},)"
                          R"("rate_limits":{"five_hour":{"used_percentage":%1,"resets_at":%2},)"
                          R"("seven_day":{"used_percentage":%3,"resets_at":%4}}})")
        .arg(fivePct)
        .arg(now + fiveResetSec)
        .arg(weekPct)
        .arg(now + 5 * 86400)
        .toUtf8();
}

constexpr qint64 kNow = 1798690000000; // between the fixtures' _received_at and their resets

// a loopback web that answers fixed bodies by path and records the Authorization it got
class FakeWeb : public QTcpServer {
public:
    QHash<QByteArray, QPair<int, QByteArray>> routes;
    QList<QByteArray> auths;
    QStringList paths;
    FakeWeb() {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection())
                connect(s, &QTcpSocket::readyRead, s, [this, s] {
                    const QByteArray req = s->readAll();
                    const QByteArray path = req.split(' ').value(1).split('?').value(0);
                    paths << QString::fromLatin1(path);
                    for (const auto &line : req.split('\n'))
                        if (line.toLower().startsWith("authorization:"))
                            auths << line.mid(14).trimmed();
                    const auto r = routes.value(path, {404, QByteArray("{}")});
                    s->write("HTTP/1.1 " + QByteArray::number(r.first) + " X\r\nContent-Type: application/json\r\n"
                             "Content-Length: " + QByteArray::number(r.second.size()) + "\r\nConnection: close\r\n\r\n" + r.second);
                    s->disconnectFromHost();
                });
        });
    }
    QString addr() const { return QStringLiteral("127.0.0.1:%1").arg(serverPort()); }
};

void makeCcSwitchDb(const QString &path, const QString &claudeBase, const QString &codexBase) {
    sqlite3 *db = nullptr;
    QCOMPARE(sqlite3_open(QFile::encodeName(path).constData(), &db), SQLITE_OK);
    QCOMPARE(sqlite3_exec(db, "CREATE TABLE providers (id TEXT NOT NULL, app_type TEXT NOT NULL, name TEXT NOT NULL, "
                              "settings_config TEXT NOT NULL, website_url TEXT, is_current BOOLEAN NOT NULL DEFAULT 0, "
                              "PRIMARY KEY (id, app_type)); PRAGMA journal_mode=WAL;",
                          nullptr, nullptr, nullptr),
             SQLITE_OK);
    const auto add = [&](const char *id, const char *app, const char *name, const QString &sc, int cur) {
        sqlite3_stmt *st = nullptr;
        QCOMPARE(sqlite3_prepare_v2(db, "INSERT INTO providers (id, app_type, name, settings_config, is_current) VALUES (?,?,?,?,?)",
                                    -1, &st, nullptr),
                 SQLITE_OK);
        const QByteArray scb = sc.toUtf8();
        sqlite3_bind_text(st, 1, id, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 2, app, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 3, name, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 4, scb.constData(), int(scb.size()), SQLITE_TRANSIENT);
        sqlite3_bind_int(st, 5, cur);
        QCOMPARE(sqlite3_step(st), SQLITE_DONE);
        sqlite3_finalize(st);
    };
    add("official", "claude", "Claude Official", QStringLiteral("{}"), 0);
    add("hx", "claude", "HX-Api-CC", QStringLiteral("{\"env\":{\"ANTHROPIC_BASE_URL\":\"%1\",\"ANTHROPIC_AUTH_TOKEN\":\"sk-cc\"}}").arg(claudeBase), 1);
    const auto codexConfig = [](const QString &toml, const char *key) {
        QJsonObject auth;
        if (key)
            auth.insert(QStringLiteral("OPENAI_API_KEY"), QString::fromLatin1(key));
        return QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("auth"), auth}, {QStringLiteral("config"), toml}})
                                     .toJson(QJsonDocument::Compact));
    };
    add("hx", "codex", "HX-Api",
        codexConfig(QStringLiteral("model_provider = 'hx'\n\n[model_providers.hx]\nname = 'hx'\nbase_url = '%1'\n").arg(codexBase)
                        .replace(QLatin1Char('\''), QLatin1Char('"')), "sk-cx"), 1);
    add("off", "codex", "Other", codexConfig(QStringLiteral("base_url = 'https://x.example/v1'").replace(QLatin1Char('\''), QLatin1Char('"')), nullptr), 0);
    sqlite3_close(db);
}

} // namespace

class TstAiQuota : public QObject {
    Q_OBJECT
private slots:
    void claudeStatuslineWindows() {
        const auto s = parseClaudeStatus(fixture("claude-status.json"), kNow);
        QVERIFY(s);
        QCOMPARE(s->windows.size(), 2);
        QCOMPARE(s->windows.at(0).label, QStringLiteral("5 小时"));
        QCOMPARE(s->windows.at(0).used, 0.425);
        QCOMPARE(s->windows.at(0).resetsAt, 1798700000000LL);
        QCOMPARE(s->windows.at(1).label, QStringLiteral("每周"));
        QCOMPARE(s->windows.at(1).used, 0.61);
        QCOMPARE(s->receivedAt, 1798690000000LL);
        QCOMPARE(s->model, QStringLiteral("Opus 4.1"));
    }

    void claudeWindowPastResetStartsOver() {
        const auto s = parseClaudeStatus(fixture("claude-status.json"), 1798800000000);
        QVERIFY(s);
        QVERIFY(s->windows.at(0).reset);
        QCOMPARE(s->windows.at(0).used, 0.0);
        QVERIFY(!s->windows.at(1).reset); // the week has not reset yet
    }

    void claudeThroughRelayHasNoWindows() {
        // the owner's Claude Code talks to a local relay: the statusline carries no rate_limits
        const auto s = parseClaudeStatus(fixture("claude-relay.json"), kNow);
        QVERIFY(s);
        QVERIFY(s->windows.isEmpty());
        QCOMPARE(s->model, QStringLiteral("workbuddy/deepseek-v4.1-flash"));
        QVERIFY(!parseClaudeStatus("not json", kNow));
        QVERIFY(!parseClaudeStatus("{\"other\":1}", kNow));
    }

    void codexLastTokenCountWithLimits() {
        const auto l = parseCodexRollout(fixture("codex-rollout.jsonl"), kNow);
        QVERIFY(l.sawTokenCount);
        QCOMPARE(l.windows.size(), 2);
        // the 10:03 event (the 10:04 one has no windows); shorter window first
        QCOMPARE(l.windows.at(0).label, QStringLiteral("5 小时"));
        QCOMPARE(l.windows.at(0).used, 0.86);
        QCOMPARE(l.windows.at(1).label, QStringLiteral("每周"));
        QCOMPARE(l.windows.at(1).used, 0.10);
        QCOMPARE(l.plan, QStringLiteral("plus"));
        QCOMPARE(l.at, QDateTime::fromString(QStringLiteral("2026-12-30T10:03:00.000Z"), Qt::ISODateWithMs).toMSecsSinceEpoch());
    }

    void codexTailCutMidLine() {
        const QByteArray all = fixture("codex-rollout.jsonl");
        const auto l = parseCodexRollout(all.mid(all.indexOf("token_count") + 5), kNow);
        QCOMPARE(l.windows.size(), 2);
    }

    void codexThirdPartyProvider() {
        // the owner's Codex runs on magpie: token_count events, all limits null
        const QByteArray text = fixture("codex-magpie.jsonl");
        const auto l = parseCodexRollout(text, kNow);
        QVERIFY(l.sawTokenCount);
        QVERIFY(l.windows.isEmpty());
        QCOMPARE(codexModelProvider(text), QStringLiteral("magpie"));
        QCOMPARE(codexModelProvider(fixture("codex-rollout.jsonl")), QStringLiteral("openai"));
    }

    void codexRolloutsNewestFirst() {
        QTemporaryDir dir;
        const QString s = dir.path();
        QVERIFY(QDir().mkpath(s + "/2026/11/30"));
        QVERIFY(QDir().mkpath(s + "/2026/12/28"));
        QVERIFY(QDir().mkpath(s + "/2026/12/03"));
        QVERIFY(QDir().mkpath(s + "/notes"));
        writeFile(s + "/2026/11/30/rollout-a.jsonl", "{}");
        writeFile(s + "/2026/12/03/rollout-b.jsonl", "{}");
        writeFile(s + "/2026/12/28/rollout-c.jsonl", "{}");
        writeFile(s + "/2026/12/28/other.txt", "{}");
        const QStringList got = codexRollouts(s, 2);
        QCOMPARE(got.size(), 2);
        QVERIFY(got.at(0).endsWith("12/28/rollout-c.jsonl"));
        QVERIFY(got.at(1).endsWith("12/03/rollout-b.jsonl"));
    }

    void deepseekBalance() {
        const auto b = parseDeepseekBalance(fixture("deepseek-balance.json"));
        QVERIFY(b);
        QCOMPARE(b->balance, QStringLiteral("¥86.40"));
        QVERIFY(!b->alert);
        QVERIFY(b->note.contains(QStringLiteral("充值 ¥80.00")));
        const auto empty = parseDeepseekBalance(R"({"is_available":false,"balance_infos":[{"currency":"USD","total_balance":"0.00"}]})");
        QVERIFY(empty && empty->alert);
        QCOMPARE(empty->balance, QStringLiteral("$0.00"));
        QVERIFY(!parseDeepseekBalance(R"({"error":{"message":"Authentication Fails"}})"));
    }

    void pillRule() {
        QuotaSource s;
        s.name = QStringLiteral("Codex");
        s.windows = {makeWindow(300, 79, kNow + 3 * 3600000, kNow)};
        QVERIFY(!quotaAlert({s}, kNow, 80, 30));
        s.windows = {makeWindow(300, 80, kNow + 3 * 3600000, kNow)};
        QVERIFY(quotaAlert({s}, kNow, 80, 30));
        // half used and resetting within 30 minutes
        s.windows = {makeWindow(300, 55, kNow + 20 * 60000, kNow)};
        QVERIFY(quotaAlert({s}, kNow, 80, 30));
        s.windows = {makeWindow(300, 30, kNow + 20 * 60000, kNow)};
        QVERIFY(!quotaAlert({s}, kNow, 80, 30));
        // a window already reset never alerts
        s.windows = {makeWindow(300, 99, kNow - 1000, kNow)};
        QVERIFY(!quotaAlert({s}, kNow, 80, 30));
        // the clock wakes at the soon span, then at the reset
        s.windows = {makeWindow(300, 60, kNow + 3600000, kNow)};
        QCOMPARE(nextQuotaChange({s}, kNow, 30), kNow + 30 * 60000);
        QCOMPARE(nextQuotaChange({s}, kNow + 31 * 60000, 30), kNow + 3600000);
        QString who;
        QCOMPARE(maxUsed({s}, &who), 0.6);
        QCOMPARE(who, QStringLiteral("Codex 5 小时"));
    }


    void magpieTimes() {
        QCOMPARE(parseMagpieTime(QStringLiteral("Mon 2026-12-28 2:48 AM (UTC+08:00)")),
                 QDateTime::fromString(QStringLiteral("2026-12-27T18:48:00Z"), Qt::ISODate).toMSecsSinceEpoch());
        QCOMPARE(parseMagpieTime(QStringLiteral("Thu 2026-12-31 11:59 PM (UTC+08:00)")),
                 QDateTime::fromString(QStringLiteral("2026-12-31T15:59:00Z"), Qt::ISODate).toMSecsSinceEpoch());
        QCOMPARE(parseMagpieTime(QStringLiteral("Sat 2026-11-07 12:05 PM (UTC-05:00)")),
                 QDateTime::fromString(QStringLiteral("2026-11-07T17:05:00Z"), Qt::ISODate).toMSecsSinceEpoch());
        QVERIFY(parseMagpieTime(QStringLiteral("2026-12-28T02:48:00+08:00")) > 0);
        QCOMPARE(parseMagpieTime(QStringLiteral("soon")), 0);
    }

    void magpieLiveAccounts() {
        QTemporaryDir icons;
        writeFile(icons.path() + "/relay.webp", "x");
        const qint64 now = QDateTime::fromString(QStringLiteral("2027-01-01T10:00:00Z"), Qt::ISODate).toMSecsSinceEpoch();
        const auto list = parseMagpieQuotas(fixture("magpie-quotas.json"), icons.path(), now);
        QCOMPARE(list.size(), 3);
        // a refused sign-in: magpie's words, no numbers, not an alert (nothing ran out)
        QCOMPARE(list.at(0).id, QStringLiteral("magpie:workbuddy:0"));
        QCOMPARE(list.at(0).origin, QStringLiteral("喜鹊"));
        QCOMPARE(list.at(0).brand, QStringLiteral("workbuddy"));
        QCOMPARE(list.at(0).account, QStringLiteral("so…e@example.com"));
        QVERIFY(list.at(0).note.contains(QStringLiteral("Sign in")));
        QVERIFY(!list.at(0).alert);
        QVERIFY(!list.at(0).hasData());
        // main window first, magpie's "aside" after; used is a percentage; a read error marks it old
        const QuotaSource &wb = list.at(1);
        QCOMPARE(wb.brand, QStringLiteral("workbuddy"));
        QCOMPARE(wb.windows.size(), 2);
        QCOMPARE(wb.windows.at(0).label, QStringLiteral("Total credits"));
        QCOMPARE(wb.windows.at(0).used, 0.2);
        QCOMPARE(wb.windows.at(1).label, QStringLiteral("Credits"));
        QCOMPARE(wb.windows.at(1).used, 0.4);
        QCOMPARE(wb.windows.at(0).resetsAt, QDateTime::fromString(QStringLiteral("2027-01-31T15:59:00Z"), Qt::ISODate).toMSecsSinceEpoch());
        QVERIFY(wb.status.contains(QStringLiteral("读取失败")));
        QVERIFY(wb.updatedAt > 0);
        // a relay account: the balance and magpie's own icon file
        QCOMPARE(list.at(2).balance, QStringLiteral("$9513.40"));
        QCOMPARE(list.at(2).icon, QUrl::fromLocalFile(icons.path() + "/relay.webp").toString());
        QVERIFY(list.at(2).brand.isEmpty());
        const QVariantMap row = list.at(1).toVariantMap();
        QCOMPARE(row.value("provider").toString(), QStringLiteral("workbuddy")); // the resident bar's logo key
        QCOMPARE(row.value("origin").toString(), QStringLiteral("喜鹊"));
    }

    void magpieCacheFile() {
        const qint64 now = QDateTime::fromString(QStringLiteral("2027-01-01T10:00:00Z"), Qt::ISODate).toMSecsSinceEpoch();
        const auto list = parseMagpieQuotas(fixture("magpie-cache.json"), QStringLiteral("/nonexistent"), now);
        QCOMPARE(list.size(), 2);
        const QuotaSource &askgo = list.at(0);
        QCOMPARE(askgo.balance, QStringLiteral("305 积分")); // a window with only a balance is the balance
        QVERIFY(askgo.windows.isEmpty());
        QCOMPARE(askgo.icon, QStringLiteral("image://appicon/magpie")); // no logo file, no brand: magpie's mark
        QCOMPARE(askgo.status, QStringLiteral("喜鹊未运行 · 缓存"));
        // Kiro's window reset on Dec 1 and magpie has not read it since: full again, waiting
        QCOMPARE(list.at(1).brand, QStringLiteral("kiro"));
        QVERIFY(list.at(1).windows.at(0).reset);
        QCOMPARE(list.at(1).windows.at(0).used, 0.0);
    }

    void magpieGatewayLoopbackOnly() {
        QCOMPARE(magpieGateway(R"({"addr":"127.0.0.1:3425","pid":1})").toString(), QStringLiteral("http://127.0.0.1:3425"));
        QVERIFY(magpieGateway(R"({"addr":"10.0.0.2:3425"})").isEmpty());
        QVERIFY(magpieGateway("{}").isEmpty());
    }

    void routesFromSettings() {
        const auto c = claudeRoute(fixture("claude-settings-relay.json"));
        QVERIFY(c);
        QCOMPARE(c->host(), QStringLiteral("relay.example.com"));
        QCOMPARE(c->key, QStringLiteral("sk-test-claude"));
        QVERIFY(!c->isLoopback());
        QCOMPARE(relayRoot(c->base).toString(), QStringLiteral("https://relay.example.com"));
        const auto x = codexRoute(fixture("codex-config-magpie.toml"));
        QVERIFY(x);
        QCOMPARE(x->base.port(), 3425); // the selected provider's section, not the first base_url
        QVERIFY(x->isLoopback());
        QVERIFY(x->key.isEmpty()); // no env_key: no key at all (never auth.json's official one)
        QVERIFY(!codexRoute(QByteArray("model_provider = \"openai\"\n"))); // the official login
        QVERIFY(!claudeRoute(R"({"env":{}})"));
    }

    // PRIVACY: the official OpenAI key in ~/.codex/auth.json never goes to a relay; a key only goes to the host of
    // the provider it is configured for (its env_key)
    void codexKeyOnlyFromItsEnvKey() {
        const QByteArray toml = "model_provider = \"relay\"\n[model_providers.relay]\nbase_url = \"https://relay.example.net/v1\"\n"
                                "env_key = \"HX_TEST_RELAY_KEY\"\n";
        qunsetenv("HX_TEST_RELAY_KEY");
        auto r = codexRoute(toml);
        QVERIFY(r);
        QVERIFY(r->key.isEmpty());
        qputenv("HX_TEST_RELAY_KEY", "sk-relay");
        r = codexRoute(toml);
        QCOMPARE(r->key, QStringLiteral("sk-relay"));
        qunsetenv("HX_TEST_RELAY_KEY");
        const auto noEnv = codexRoute("model_provider = \"relay\"\n[model_providers.relay]\nbase_url = \"https://relay.example.net/v1\"\n");
        QVERIFY(noEnv);
        QVERIFY(noEnv->key.isEmpty());
    }

    void providerNeverSendsOfficialKeyToRelay() {
        FakeWeb relay;
        relay.routes.insert("/api/usage/token", {200, fixture("newapi-usage.json")});
        QTemporaryDir home;
        QVERIFY(QDir().mkpath(home.path() + "/.codex"));
        writeFile(home.path() + "/.codex/config.toml",
                  QStringLiteral("model_provider = \"relay\"\n[model_providers.relay]\nbase_url = \"http:/" "/%1/v1\"\n").arg(relay.addr()).toUtf8());
        writeFile(home.path() + "/.codex/auth.json", R"({"OPENAI_API_KEY":"sk-official-openai"})");
        const auto cfg = Config::fromJson(QStringLiteral(R"({"providers":{"aiquota":{"claude_status_files":["%1/x.json"],)"
                                                         R"("claude_dir":"%1/.claude","codex_dir":"%1/.codex","magpie_dir":"%1/nomagpie",)"
                                                         R"("ccswitch_db":"%1/none.db"}}})")
                                              .arg(home.path())
                                              .toUtf8());
        AiQuotaProvider p(cfg);
        QTRY_COMPARE_WITH_TIMEOUT(p.routes().size(), 1, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!p.sources().isEmpty() && p.sources().last().status == QStringLiteral("未配置密钥"), 5000);
        QTest::qWait(300);
        QVERIFY(relay.paths.isEmpty()); // nothing asked without a key of its own
        QVERIFY(relay.auths.isEmpty()); // and the official key never went out
    }

    void ccSwitchCurrentProviders() {
        QTemporaryDir dir;
        const QString db = dir.path() + "/cc-switch.db";
        makeCcSwitchDb(db, QStringLiteral("https://ai.example.org"), QStringLiteral("https://ai.example.org/v1"));
        const auto routes = readCcSwitch(db);
        QCOMPARE(routes.size(), 2);
        QCOMPARE(routes.at(0).app, QStringLiteral("claude"));
        QCOMPARE(routes.at(0).name, QStringLiteral("HX-Api-CC"));
        QCOMPARE(routes.at(0).origin, QStringLiteral("CC Switch"));
        QCOMPARE(routes.at(0).key, QStringLiteral("sk-cc"));
        QCOMPARE(routes.at(1).app, QStringLiteral("codex"));
        QCOMPARE(routes.at(1).host(), QStringLiteral("ai.example.org"));
        QCOMPARE(routes.at(1).key, QStringLiteral("sk-cx"));
        QVERIFY(readCcSwitch(dir.path() + "/none.db").isEmpty());
    }

    void relayUsageShapes() {
        const auto n = parseNewApiTokenUsage(fixture("newapi-usage.json"));
        QVERIFY(n);
        QCOMPARE(n->balance, QStringLiteral("$7.50"));
        QCOMPARE(n->windows.size(), 1);
        QCOMPARE(n->windows.at(0).used, 0.25);
        QVERIFY(!n->alert);
        QVERIFY(!parseNewApiTokenUsage(R"({"success":false,"message":"无效的令牌"})"));
        const auto b = parseBillingUsage(R"({"hard_limit_usd":20,"access_until":0})", R"({"total_usage":500})");
        QVERIFY(b);
        QCOMPARE(b->balance, QStringLiteral("$15.00"));
        QCOMPARE(b->windows.at(0).used, 0.25);
        QVERIFY(!parseBillingUsage("{}", "{}"));
    }

    void providerShowsMagpieAndRelays() {
        FakeWeb magpie;
        magpie.routes.insert("/v1/magpie/quotas", {200, fixture("magpie-quotas.json")});
        FakeWeb relay; // CC Switch's current Claude provider: a new-api relay
        relay.routes.insert("/api/usage/token", {200, fixture("newapi-usage.json")});
        QTemporaryDir home;
        const QString mp = home.path() + "/magpie";
        QVERIFY(QDir().mkpath(mp + "/icons"));
        writeFile(mp + "/gateway.json", QStringLiteral(R"({"addr":"%1"})").arg(magpie.addr()).toUtf8());
        makeCcSwitchDb(home.path() + "/cc.db", QStringLiteral("http://%1").arg(relay.addr()), QStringLiteral("http://127.0.0.1:1/v1"));
        // Claude Code itself goes through magpie: its empty official record is not shown
        QVERIFY(QDir().mkpath(home.path() + "/.claude"));
        writeFile(home.path() + "/.claude/settings.json",
                  QStringLiteral("{\"env\":{\"ANTHROPIC_BASE_URL\":\"http:/" "/%1\",\"ANTHROPIC_AUTH_TOKEN\":\"sk-m\"}}").arg(magpie.addr()).toUtf8());
        const auto cfg = Config::fromJson(QStringLiteral(R"({"providers":{"aiquota":{"claude_status_files":["%1/x.json"],)"
                                                         R"("claude_dir":"%1/.claude","codex_dir":"%1/.codex","magpie_dir":"%2",)"
                                                         R"("ccswitch_db":"%1/cc.db"}}})")
                                              .arg(home.path(), mp)
                                              .toUtf8());
        AiQuotaProvider p(cfg);
        // Claude Code -> magpie is not a relay of its own; CC Switch's Claude relay and Codex relay are (read off the
        // GUI thread, so they arrive a moment later)
        QTRY_COMPARE_WITH_TIMEOUT(p.routes().size(), 2, 5000);
        const auto isClaudeRelay = [](const QuotaSource &s) { return s.id.startsWith(QLatin1String("relay:claude:")); };
        const auto relayIn = [&] {
            const auto now = p.sources(); // one copy: begin and end of the same list
            return std::any_of(now.cbegin(), now.cend(), [&](const QuotaSource &s) { return isClaudeRelay(s) && s.hasData(); });
        };
        QTRY_VERIFY_WITH_TIMEOUT(relayIn(), 5000);
        const auto list = p.sources();
        QVERIFY(std::none_of(list.cbegin(), list.cend(), [](const QuotaSource &s) { return s.id == QLatin1String("claude"); }));
        QCOMPARE(list.at(0).id, QStringLiteral("magpie:workbuddy:0"));
        QVERIFY(list.size() >= 4); // magpie's three, the Claude relay, and the Codex relay once its refusal is in
        QVERIFY(magpie.paths.contains(QStringLiteral("/v1/magpie/quotas")));
        QVERIFY(magpie.auths.isEmpty()); // magpie is asked without any key
        QCOMPARE(relay.auths, QList<QByteArray>{"Bearer sk-cc"}); // CC Switch's key, to CC Switch's host only
        const auto it = std::find_if(list.cbegin(), list.cend(), isClaudeRelay);
        QCOMPARE(it->name, QStringLiteral("HX-Api-CC"));
        QCOMPARE(it->origin, QStringLiteral("CC Switch"));
        QCOMPARE(it->balance, QStringLiteral("$7.50"));
        const auto cards = p.cards();
        QCOMPARE(cards.size(), 1);
        QVERIFY(cards.first().subtitle.contains(QStringLiteral("WorkBuddy AI")));
        QVERIFY(!cards.first().items.first().toMap().value("account").toString().contains(QStringLiteral("someone")));
    }

    void providerRelayDown() {
        FakeWeb down;
        down.routes.insert("/api/usage/token", {502, QByteArray("error code: 502")});
        QTemporaryDir home;
        QVERIFY(QDir().mkpath(home.path() + "/.claude"));
        writeFile(home.path() + "/.claude/settings.json",
                  QStringLiteral("{\"env\":{\"ANTHROPIC_BASE_URL\":\"http:/" "/%1/v1\",\"ANTHROPIC_AUTH_TOKEN\":\"sk-r\"}}").arg(down.addr()).toUtf8());
        const auto cfg = Config::fromJson(QStringLiteral(R"({"providers":{"aiquota":{"claude_status_files":["%1/x.json"],)"
                                                         R"("claude_dir":"%1/.claude","codex_dir":"%1/.codex","magpie_dir":"%1/nomagpie",)"
                                                         R"("ccswitch_db":"%1/none.db"}}})")
                                              .arg(home.path())
                                              .toUtf8());
        AiQuotaProvider p(cfg);
        QTRY_VERIFY_WITH_TIMEOUT(!p.sources().isEmpty() && !p.sources().last().status.isEmpty(), 5000);
        const QuotaSource s = p.sources().last();
        QCOMPARE(s.status, QStringLiteral("中转站无法访问 (HTTP 502)"));
        QCOMPARE(s.origin, QStringLiteral("Claude Code 设置"));
        QCOMPARE(down.paths, QStringList{QStringLiteral("/api/usage/token")}); // down: no second endpoint tried
        // the official Claude record (no numbers) is not shown: Claude goes through this relay
        const auto after = p.sources();
        QVERIFY(std::none_of(after.cbegin(), after.cend(), [](const QuotaSource &q) { return q.id == QLatin1String("claude"); }));
    }

    void providerMagpieDownUsesCache() {
        QTemporaryDir home;
        const QString mp = home.path() + "/magpie";
        QVERIFY(QDir().mkpath(mp));
        writeFile(mp + "/gateway.json", R"({"addr":"127.0.0.1:1"})"); // nothing listens there
        writeFile(mp + "/quotas.json", fixture("magpie-cache.json"));
        const auto cfg = Config::fromJson(QStringLiteral(R"({"providers":{"aiquota":{"claude_status_files":["%1/x.json"],)"
                                                         R"("claude_dir":"%1/.claude","codex_dir":"%1/.codex","magpie_dir":"%2",)"
                                                         R"("ccswitch_db":"%1/none.db"}}})")
                                              .arg(home.path(), mp)
                                              .toUtf8());
        AiQuotaProvider p(cfg);
        QTRY_COMPARE_WITH_TIMEOUT(p.sources().size(), 2, 5000);
        QCOMPARE(p.sources().at(0).status, QStringLiteral("喜鹊未运行 · 缓存"));
        QCOMPARE(p.sources().at(0).name, QStringLiteral("AskGo"));
        QCOMPARE(p.cards().size(), 1);
    }

    void providerCardFromFilesAndWatch() {
        QTemporaryDir home;
        const QString status = home.path() + "/tt-status.json";
        const QString codex = home.path() + "/codex";
        QVERIFY(QDir().mkpath(codex + "/sessions/2026/12/30"));
        writeFile(status, claudeStatus(42, 2 * 3600, 61));
        writeFile(codex + "/sessions/2026/12/30/rollout-x.jsonl", fixture("codex-magpie.jsonl"));
        const auto cfg = Config::fromJson(QStringLiteral(R"({"providers":{"aiquota":{"claude_status_files":["%1"],)"
                                                         R"("claude_dir":"%2/none","codex_dir":"%3","local":false}}})")
                                              .arg(status, home.path(), codex)
                                              .toUtf8());
        AiQuotaProvider p(cfg);
        auto cards = p.cards();
        QCOMPARE(cards.size(), 1);
        Card c = cards.first();
        QCOMPARE(c.id, QStringLiteral("aiquota/all"));
        QCOMPARE(c.kind, QStringLiteral("quota"));
        QCOMPARE(c.items.size(), 2);
        QCOMPARE(c.urgency, 0); // 61 % is under 80 %
        QCOMPARE(c.value, QStringLiteral("Claude Code 每周剩 39%"));
        QCOMPARE(c.items.at(0).toMap().value("model").toString(), QStringLiteral("Opus 4.1")); // the page names it
        const QVariantMap codexRow = c.items.at(1).toMap();
        QCOMPARE(codexRow.value("name").toString(), QStringLiteral("Codex"));
        QVERIFY(codexRow.value("note").toString().contains(QStringLiteral("magpie")));
        QVERIFY(p.watchedPaths().contains(status));
        QVERIFY(p.watchedPaths().contains(codex + "/sessions/2026/12/30/rollout-x.jsonl"));

        // Claude Code writes a new statusline: the watcher, not a timer, brings the card up to the pill
        QSignalSpy spy(&p, &Provider::cardsChanged);
        writeFile(status, claudeStatus(91, 2 * 3600, 61));
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
        c = p.cards().first();
        QCOMPARE(c.urgency, 1);
        QCOMPARE(c.value, QStringLiteral("Claude Code 5 小时剩 9%"));

        // a new Codex session with official limits shows up in a new day dir
        QVERIFY(QDir().mkpath(codex + "/sessions/2026/12/31"));
        QByteArray official = fixture("codex-rollout.jsonl");
        const qint64 later = QDateTime::currentSecsSinceEpoch() + 3600;
        official.replace("1798700000", QByteArray::number(later)).replace("1799000000", QByteArray::number(later + 86400));
        writeFile(codex + "/sessions/2026/12/31/rollout-y.jsonl", official);
        QTRY_VERIFY_WITH_TIMEOUT(p.sources().value(1).windows.size() == 2, 5000);
        QCOMPARE(p.sources().value(1).plan, QStringLiteral("plus"));
    }

    void providerWithoutToolsHasNoCard() {
        QTemporaryDir home;
        const auto cfg = Config::fromJson(QStringLiteral(R"({"providers":{"aiquota":{"claude_status_files":["%1/x.json"],)"
                                                         R"("claude_dir":"%1/.claude","codex_dir":"%1/.codex","local":false}}})")
                                              .arg(home.path())
                                              .toUtf8());
        AiQuotaProvider p(cfg);
        QVERIFY(p.cards().isEmpty());
        // nothing to watch but the parent dir of the statusline file, in case it appears
        QCOMPARE(p.watchedPaths(), QStringList{home.path()});
    }
};

QTEST_GUILESS_MAIN(TstAiQuota)
#include "tst_aiquota.moc"
