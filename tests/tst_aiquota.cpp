// AI quota: Claude Code statusline and Codex rollout files parsed into windows, the card the provider builds from
// them, the pill rule, and that a file change (not a timer) wakes the provider. Fixtures: tests/fixtures/aiquota
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include "core/config.h"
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

    void providerCardFromFilesAndWatch() {
        QTemporaryDir home;
        const QString status = home.path() + "/tt-status.json";
        const QString codex = home.path() + "/codex";
        QVERIFY(QDir().mkpath(codex + "/sessions/2026/12/30"));
        writeFile(status, claudeStatus(42, 2 * 3600, 61));
        writeFile(codex + "/sessions/2026/12/30/rollout-x.jsonl", fixture("codex-magpie.jsonl"));
        const auto cfg = Config::fromJson(QStringLiteral(R"({"providers":{"aiquota":{"claude_status_files":["%1"],)"
                                                         R"("claude_dir":"%2/none","codex_dir":"%3"}}})")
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
                                                         R"("claude_dir":"%1/.claude","codex_dir":"%1/.codex"}}})")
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
