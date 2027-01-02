// pxy: SSE line parser across chunk boundaries, hx-pxyd JSON shapes, provider card from stream events
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

#include "core/sse_parser.h"
#include "providers/pxy_parse.h"
#include "providers/pxy_provider.h"

using island::SseParser;

namespace {

const QByteArray kStatus =
    R"({"revision":42,"mode":"rule","tun":{"enabled":false,"available":true},"systemProxy":{"enabled":true,"applied":true},"dataplane":{"running":true}})";
const QByteArray kGroups =
    R"([{"name":"GLOBAL","type":"select","now":"x","hidden":true,"all":[]},{"name":"自动","type":"url-test","now":"y","all":[]},
        {"name":"良心云","type":"select","now":"🇯🇵日本03","hidden":false,"all":[{"name":"🇯🇵日本03","delay":89},{"name":"b","delay":0}]}])";

island::Config unreachableConfig() {
    auto cfg = island::Config::defaults();
    auto pxy = cfg.providers.value("pxy").toObject();
    pxy.insert("ports", QJsonArray{1}); // nothing listens on port 1
    cfg.providers.insert("pxy", pxy);
    return cfg;
}

} // namespace

class TstPxy : public QObject {
    Q_OBJECT
private slots:
    void parsesEventsAcrossChunks() {
        SseParser p;
        QVERIFY(p.feed("event: sta").isEmpty());
        QVERIFY(p.feed("te\r\ndata: {\"a\":").isEmpty());
        const auto events = p.feed("1}\r\n\r\n: heartbeat\n\nevent: traffic\ndata: {\"up\":5}\n\n");
        QCOMPARE(events.size(), 2);
        QCOMPARE(events[0].event, QString("state"));
        QCOMPARE(events[0].data, QByteArray("{\"a\":1}"));
        QCOMPARE(events[1].event, QString("traffic"));
    }

    void joinsMultiLineDataAndDefaultsEventName() {
        SseParser p;
        const auto events = p.feed("data: one\ndata:two\nid: 7\n\n");
        QCOMPARE(events.size(), 1);
        QCOMPARE(events[0].event, QString("message"));
        QCOMPARE(events[0].data, QByteArray("one\ntwo"));
        QCOMPARE(events[0].id, QString("7"));
        QVERIFY(p.feed("\n\n").isEmpty());
    }

    void parsesDaemonShapes() {
        const auto info = island::parsePxyInfo(R"({"features":["auth","client"],"client_token_file":"/t"})");
        QVERIFY(info && info->client);
        QCOMPARE(info->tokenFile, QString("/t"));
        QVERIFY(!island::parsePxyInfo(R"({"features":["auth"]})")->client);
        QVERIFY(island::parsePxyInfo(R"({"application":"HX-Pxy"})")->client);

        const auto s = island::parsePxyStatus(kStatus);
        QVERIFY(s && s->systemProxy && !s->tun && s->dataplaneRunning);
        QCOMPARE(s->mode, QString("rule"));

        const auto n = island::parsePxyNode(kGroups);
        QVERIFY(n);
        QCOMPARE(n->group, QString("良心云"));
        QCOMPARE(n->now, QString("🇯🇵日本03"));
        QCOMPARE(n->delay, 89);

        const auto t = island::parsePxyTraffic(R"({"up":1234,"down":5678901})");
        QCOMPARE(t->down, qint64(5678901));
        QCOMPARE(island::formatRate(5678901), QString("5.4 MB/s"));
        QCOMPARE(island::formatRate(512), QString("512 B/s"));
    }

    void providerBuildsCardFromStream() {
        island::PxyProvider p(unreachableConfig());
        QVERIFY(p.cards().isEmpty());
        QSignalSpy changed(&p, &island::Provider::cardsChanged);
        QCOMPARE(p.ingest("event: state\ndata: " + kStatus + "\n\nevent: groups\ndata: " +
                          QJsonDocument::fromJson(kGroups).toJson(QJsonDocument::Compact) + "\n\n"),
                 2);
        QCOMPARE(changed.count(), 2);
        const auto cards = p.cards();
        QCOMPARE(cards.size(), 1);
        QCOMPARE(cards[0].id, QString("pxy/main"));
        QVERIFY(cards[0].active);
        QCOMPARE(cards[0].urgency, 0);
        QCOMPARE(cards[0].subtitle, QString("🇯🇵日本03 · 89 ms"));
        QStringList actions;
        for (const auto &a : cards[0].actions)
            actions << a.id;
        QCOMPARE(actions, (QStringList{"system-proxy", "tun", "fastest"}));
        // Collapsed: traffic samples are dropped, nothing re-renders
        QCOMPARE(p.ingest("event: traffic\ndata: {\"up\":1,\"down\":2}\n\n"), 1);
        QCOMPARE(changed.count(), 2);
        QVERIFY(p.cards()[0].value.isEmpty());
    }

    // HX 应用 lists running apps only: when hx-pxyd goes away the card leaves, and comes back with it (#117 row 17)
    void cardLeavesWhenDaemonStops() {
        island::PxyProvider p(unreachableConfig());
        p.ingest("event: state\ndata: " + kStatus + "\n\n");
        QCOMPARE(p.cards().size(), 1);
        QSignalSpy changed(&p, &island::Provider::cardsChanged);
        p.disconnected();
        QVERIFY(p.cards().isEmpty());
        QCOMPARE(changed.count(), 1);
        p.disconnected(); // already gone: nothing new
        QCOMPARE(changed.count(), 1);
        p.ingest("event: state\ndata: " + kStatus + "\n\n");
        QCOMPARE(p.cards().size(), 1);
    }

    void brokenDataplaneNeedsAttention() {
        island::PxyProvider p(unreachableConfig());
        QByteArray down = kStatus;
        down.replace("\"running\":true", "\"running\":false");
        p.ingest("event: state\ndata: " + down + "\n\n");
        QCOMPARE(p.cards()[0].urgency, 2);
    }
};

QTEST_GUILESS_MAIN(TstPxy)
#include "tst_pxy.moc"
