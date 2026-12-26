// webx: snapshot parsing, ETag round trip against a loopback fake server (200 then 304), reminders shape, fired write-back
#include <algorithm>

#include <QJsonDocument>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

#include "core/config.h"
#include "core/http.h"
#include "providers/reminder_scheduler.h"
#include "providers/webx_client.h"
#include "providers/webx_provider.h"

using island::WebxClient;
using island::WebxSummary;

namespace {

const QByteArray kSnapshot = R"({"ok":true,"data":{"version":1,
  "services":[{"name":"a","online":true},{"name":"b","online":false},{"name":"c","online":true}],
  "attention":{"failed":1,"degraded":0,"offline":1,"circuitOpen":0,"autoDisabled":0,"total":2},
  "notifications":{"unread":4,"lastReadAt":0,"quietNow":false}}})";

// One response per connection: 304 when If-None-Match carries the ETag, else 200 with it
class FakeWebx : public QTcpServer {
public:
    QList<QByteArray> requests;
    FakeWebx() {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection())
                connect(s, &QTcpSocket::readyRead, s, [this, s] { answer(s); });
        });
    }

private:
    void answer(QTcpSocket *s) {
        const QByteArray req = s->readAll().toLower(); // Qt 6.8 sends lower-case header names
        requests << req;
        QByteArray resp;
        if (req.contains("if-none-match: \"e1\""))
            resp = "HTTP/1.1 304 Not Modified\r\nETag: \"e1\"\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        else
            resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nETag: \"e1\"\r\nConnection: close\r\nContent-Length: " +
                   QByteArray::number(kSnapshot.size()) + "\r\n\r\n" + kSnapshot;
        s->write(resp);
        s->disconnectFromHost();
    }
};

// Two silent reminders long overdue, one per deliver; sound none so no player starts on a dev machine
const QByteArray kReminders = R"({"ok":true,"data":{"items":[
  {"id":"rem_isl","name":"岛","enabled":true,"intervalMinutes":40,"title":"t","body":"","sound":{"kind":"none"},
   "sticky":true,"deliver":"island","createdAt":1,"updatedAt":1,"lastFiredAt":1,"fireCount":5,"nextInMs":0},
  {"id":"rem_wx","name":"wx","enabled":true,"intervalMinutes":40,"title":"t","body":"","sound":{"kind":"none"},
   "sticky":true,"deliver":"webx","createdAt":1,"updatedAt":1,"lastFiredAt":1,"fireCount":5,"nextInMs":0}],
  "sounds":[],"minIntervalMinutes":1}})";

// Answers GET /api/reminders with kReminders and everything else with {"ok":true}; keeps whole requests
class RoutingWebx : public QTcpServer {
public:
    QList<QByteArray> requests;
    RoutingWebx() {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection())
                connect(s, &QTcpSocket::readyRead, s, [this, s] { answer(s); });
        });
    }

private:
    void answer(QTcpSocket *s) {
        QByteArray &buf = m_buf[s];
        buf += s->readAll();
        const int head = buf.indexOf("\r\n\r\n");
        if (head < 0)
            return;
        const QByteArray lower = buf.toLower();
        const int lenAt = lower.indexOf("content-length: ");
        const int len = lenAt < 0 ? 0 : lower.mid(lenAt + 16, lower.indexOf("\r\n", lenAt) - lenAt - 16).toInt();
        if (buf.size() < head + 4 + len)
            return;
        requests << lower;
        const QByteArray body = lower.startsWith("get /api/reminders ") ? kReminders : QByteArray(R"({"ok":true})");
        s->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " +
                 QByteArray::number(body.size()) + "\r\n\r\n" + body);
        s->disconnectFromHost();
        m_buf.remove(s);
    }
    QHash<QTcpSocket *, QByteArray> m_buf;
};

} // namespace

class TstWebx : public QObject {
    Q_OBJECT
private slots:
    void parsesSnapshot() {
        const auto s = island::parseWebxSnapshot(kSnapshot);
        QVERIFY(s);
        QCOMPARE(s->online, 2);
        QCOMPARE(s->total, 3);
        QCOMPARE(s->unread, 4);
        QCOMPARE(s->attention, 2);
        QCOMPARE(s->failed, 1);
        QVERIFY(!island::parseWebxSnapshot(R"({"ok":false,"error":"x"})"));
        QVERIFY(!island::parseWebxSnapshot("not json"));
    }

    void etagRoundTrip() {
        FakeWebx server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QTemporaryDir dir;
        const QString tokenFile = dir.filePath("agent-token");
        QFile f(tokenFile);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("hxw_test\n");
        f.close();

        WebxClient client(island::makeLocalNam(this), QUrl(QString("http://127.0.0.1:%1").arg(server.serverPort())), tokenFile);
        QSignalSpy ready(&client, &WebxClient::snapshotReady);
        client.fetchSnapshot();
        QVERIFY(ready.wait(5000));
        QCOMPARE(ready.last().at(1).toBool(), true);
        QCOMPARE(client.etag(), QByteArray("\"e1\""));
        QVERIFY(server.requests.last().contains("authorization: bearer hxw_test"));
        QVERIFY(!server.requests.last().contains("if-none-match"));

        client.fetchSnapshot();
        QVERIFY(ready.wait(5000));
        QVERIFY(server.requests.last().contains("if-none-match: \"e1\""));
        QCOMPARE(ready.last().at(1).toBool(), false);
        QCOMPARE(ready.last().at(0).value<WebxSummary>().online, 2);
        QCOMPARE(client.last()->unread, 4);
    }

    void unreachableReportsFailure() {
        QTcpServer probe;
        QVERIFY(probe.listen(QHostAddress::LocalHost));
        const quint16 port = probe.serverPort();
        probe.close();
        WebxClient client(island::makeLocalNam(this), QUrl(QString("http://127.0.0.1:%1").arg(port)), "/nonexistent");
        QSignalSpy failed(&client, &WebxClient::snapshotFailed);
        QSignalSpy remFailed(&client, &WebxClient::remindersFailed);
        client.fetchSnapshot();
        client.fetchReminders();
        QVERIFY(failed.wait(5000));
        QTRY_COMPARE_WITH_TIMEOUT(remFailed.count(), 1, 5000);
    }

    void parsesReminders() {
        const QByteArray body = R"({"ok":true,"data":{"items":[{"id":"rem_1","name":"喝水提醒","enabled":false,
          "intervalMinutes":40,"title":"该喝水啦～","body":"b","sound":{"kind":"system","file":"/x/complete.oga"},
          "sticky":true,"createdAt":1,"updatedAt":2,"lastFiredAt":null,"fireCount":91,"nextInMs":0}],
          "sounds":[],"minIntervalMinutes":1}})";
        const auto items = island::parseWebxReminders(body);
        QVERIFY(items);
        const auto list = island::remindersFromJson(*items, "webx");
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].lastFiredAt, qint64(-1));
        QCOMPARE(list[0].soundFile, QString("/x/complete.oga"));
        QCOMPARE(list[0].fireCount, 91);
        QVERIFY(!list[0].enabled);
        QCOMPARE(list[0].deliver, QString("webx")); // older webx without the field
    }

    void reminderFiredPosts() {
        RoutingWebx server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QTemporaryDir dir;
        const QString tokenFile = dir.filePath("agent-token");
        QFile f(tokenFile);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("hxw_test\n");
        f.close();
        WebxClient client(island::makeLocalNam(this), QUrl(QString("http://127.0.0.1:%1").arg(server.serverPort())), tokenFile);
        client.reminderFired("rem_1", 1800000000123);
        QTRY_COMPARE_WITH_TIMEOUT(server.requests.size(), 1, 5000);
        const QByteArray req = server.requests.last();
        QVERIFY(req.startsWith("post /api/reminders/rem_1/fired "));
        QVERIFY(req.contains("authorization: bearer hxw_test"));
        QVERIFY(req.endsWith("{\"at\":1800000000123}"));
    }

    void providerWritesBackOnlyIslandDelivered() {
        RoutingWebx server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QTemporaryDir dir;
        const auto cfg = island::Config::fromJson(QJsonDocument(QJsonObject{{"providers", QJsonObject{{"webx", QJsonObject{
            {"url", QString("http://127.0.0.1:%1").arg(server.serverPort())},
            {"token_file", dir.filePath("none")},
            {"reminders_file", dir.filePath("reminders.json")}}}}}}).toJson());
        island::WebxProvider provider(cfg);
        auto firedPosts = [&] {
            QList<QByteArray> out;
            for (const auto &r : server.requests)
                if (r.contains("/fired "))
                    out << r;
            return out;
        };
        QTRY_COMPARE_WITH_TIMEOUT(provider.engine()->cards().size(), 2, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(firedPosts().size(), 1, 5000);
        const QByteArray post = firedPosts().first();
        QVERIFY(post.startsWith("post /api/reminders/rem_isl/fired "));
        const qint64 at = provider.engine()->scheduler().find("rem_isl")->lastFiredAt;
        QVERIFY(post.endsWith("{\"at\":" + QByteArray::number(at) + "}"));
        QCOMPARE(provider.engine()->scheduler().find("rem_isl")->fireCount, 6);

        provider.activate("webx/reminder/rem_isl", "done"); // no silence POST: webx plays nothing for it
        provider.activate("webx/reminder/rem_wx", "done");
        QTRY_VERIFY_WITH_TIMEOUT(std::any_of(server.requests.begin(), server.requests.end(),
                                             [](const QByteArray &r) { return r.contains("/rem_wx/silence "); }),
                                 5000);
        QTest::qWait(200);
        for (const auto &r : server.requests)
            QVERIFY(!r.contains("/rem_isl/silence "));
        QCOMPARE(firedPosts().size(), 1);
    }
};

QTEST_GUILESS_MAIN(TstWebx)
#include "tst_webx.moc"
