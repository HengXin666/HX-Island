// notify: verification codes in real-world notification texts, and the per-app unread book behind the inbox card
#include <QTest>

#include "providers/notify_parse.h"
#include "core/activation.h"
#include "providers/notify_server.h"
#include "providers/notify_provider.h"

using island::findOtp;
using island::Notice;
using island::NoticeBook;

namespace {

Notice notice(quint32 id, const QString &app, qint64 at, const QString &summary = QStringLiteral("hi")) {
    Notice n;
    n.id = id;
    n.app = app;
    n.appName = app.toUpper();
    n.icon = QStringLiteral("app:") + app;
    n.summary = summary;
    n.body = QStringLiteral("body of ") + summary;
    n.at = at;
    return n;
}

} // namespace

class TstNotify : public QObject {
    Q_OBJECT

private slots:
    // the desktop-entry hint comes from any sender: no path out of the applications dirs, no quote (#117)
    void desktopEntryIsAnIdOnly() {
        for (const char *bad : {"../../../tmp/evil", "a/b", "..evil", "x\"y", "", ".hidden", "a b"})
            QCOMPARE(island::desktopLaunchCommand(QString::fromUtf8(bad)), QString());
    }
    // takeover: persistent notifications nobody closes (timeout 0, no banner) do not pile up in the open set (#117)
    void serverOpenSetIsCapped() {
        island::NotifyServer server(QDBusConnection(QStringLiteral("none")));
        QList<QPair<uint, uint>> closed;
        connect(&server, &island::NotifyServer::NotificationClosed, this, [&](uint id, uint reason) { closed.append({id, reason}); });
        uint last = 0;
        for (int i = 0; i < island::NotifyServer::kMaxOpen + 44; ++i)
            last = server.Notify(QStringLiteral("app"), 0, QString(), QStringLiteral("s"), QString(), {}, {}, 0);
        QCOMPARE(server.openCount(), island::NotifyServer::kMaxOpen);
        QVERIFY(server.isOpen(last));
        QVERIFY(!server.isOpen(1));
        QCOMPARE(closed.size(), 44);
        QCOMPARE(closed.first(), qMakePair(1u, 1u));
        server.close(last, 2);
        QVERIFY(!server.isOpen(last));
        QCOMPARE(server.openCount(), island::NotifyServer::kMaxOpen - 1);
    }
    // spec 1.2: the xdg-activation token goes out before ActionInvoked, and only when there is one (#117 row 8)
    void activationTokenBeforeActionInvoked() {
        island::NotifyServer server(QDBusConnection(QStringLiteral("none")));
        QStringList heard;
        connect(&server, &island::NotifyServer::ActivationToken, this,
                [&](uint id, const QString &t) { heard << QStringLiteral("token %1 %2").arg(id).arg(t); });
        connect(&server, &island::NotifyServer::ActionInvoked, this,
                [&](uint id, const QString &k) { heard << QStringLiteral("action %1 %2").arg(id).arg(k); });
        const uint a = server.Notify(QStringLiteral("app"), 0, QString(), QStringLiteral("s"), QString(), {}, {}, 0);
        const uint b = server.Notify(QStringLiteral("app"), 0, QString(), QStringLiteral("s"), QString(), {}, {}, 0);
        server.invoke(a, QStringLiteral("default"), QStringLiteral("kwin-7"));
        server.invoke(b, QStringLiteral("reply"));
        QCOMPARE(heard, (QStringList{QStringLiteral("token %1 kwin-7").arg(a), QStringLiteral("action %1 default").arg(a),
                                     QStringLiteral("action %1 reply").arg(b)}));
    }
    // the token hook: "" at once without a source; a source's answer reaches a live context only
    void activationTokenSource() {
        QString got = QStringLiteral("unset");
        island::requestActivationToken(this, [&](const QString &t) { got = t; });
        QCOMPARE(got, QString());
        island::ActivationTokenDone held;
        island::setActivationTokenSource([&](island::ActivationTokenDone done) { held = std::move(done); });
        auto *ctx = new QObject;
        island::requestActivationToken(ctx, [&](const QString &t) { got = t; });
        held(QStringLiteral("tok"));
        QCOMPARE(got, QStringLiteral("tok"));
        island::requestActivationToken(ctx, [&](const QString &t) { got = t; });
        delete ctx;
        held(QStringLiteral("late"));
        QCOMPARE(got, QStringLiteral("tok")); // the context died first: dropped
        island::setActivationTokenSource({});
    }
    void safeRichTextKeepsOnlySafeMarkup() {
        using island::safeRichText;
        QCOMPARE(safeRichText("a <b>b</b> <i>i"), QString("a <b>b</b> <i>i</i>"));
        QCOMPARE(safeRichText("<a href=\"https://x.org/?a=1&amp;b=2\">看</a>"), QString("<a href=\"https://x.org/?a=1&amp;b=2\">看</a>"));
        QCOMPARE(safeRichText("<a href=\"javascript:alert(1)\">x</a>"), QString("x"));
        QCOMPARE(safeRichText("<img src=\"file:///etc/passwd\"/>hi<script>x</script>"), QString("hi"));
        QCOMPARE(safeRichText("1 < 2 & 3"), QString("1 &lt; 2 &amp; 3"));
        QCOMPARE(safeRichText("line1\nline2"), QString("line1<br>line2"));
        QCOMPARE(safeRichText("见 https://github.com/HengXin666。"),
                 QString("见 <a href=\"https://github.com/HengXin666\">https://github.com/HengXin666</a>。"));
        QCOMPARE(safeRichText("<span style=\"color:red\">&lt;b&gt;</span>"), QString("&lt;b&gt;"));
        QCOMPARE(safeRichText("验证码 482910", "482910"), QString("验证码 ••••••"));
    }
    void bannerTimeouts() {
        QCOMPARE(island::bannerTimeout(5000, 1, 6000, 10), 5000); // the app's own
        QCOMPARE(island::bannerTimeout(0, 1, 6000, 10), 0);       // never expires
        QCOMPARE(island::bannerTimeout(-1, 2, 6000, 10), 0);      // critical stays
        QCOMPARE(island::bannerTimeout(-1, 1, 6000, 10), 6600);   // the server's, stretched by the text
        QCOMPARE(island::bannerTimeout(-1, 1, 6000, 5000), 20000);
    }

    void codes_data() {
        QTest::addColumn<QString>("summary");
        QTest::addColumn<QString>("body");
        QTest::addColumn<QString>("code");
        QTest::newRow("tencent cloud") << "【腾讯云】" << "验证码：482910，5分钟内有效，请勿泄露。" << "482910";
        QTest::newRow("code first") << "" << "482910 是你的微信验证码" << "482910";
        QTest::newRow("in summary") << "验证码 7741" << "" << "7741";
        QTest::newRow("summary keyword, body code") << "Steam 登录验证码" << "<b>K7Q2M</b>" << "K7Q2M";
        QTest::newRow("google") << "Google" << "G-517204 is your Google verification code." << "517204";
        QTest::newRow("english") << "GitHub" << "Your one-time code is 93 and 830215 expires in 10 minutes" << "830215";
        QTest::newRow("otp word") << "Bank" << "OTP 2468 for txn of $1200.50" << "2468";
        QTest::newRow("traditional") << "" << "您的驗證碼為 0042" << "0042";
        QTest::newRow("mixed after number") << "" << "动态码 39AB7Z, 订单 12" << "39AB7Z";
        QTest::newRow("digits beat mixed") << "" << "校验码 A1B2 或 553311" << "553311";
        QTest::newRow("html entity") << "" << "code&nbsp;&lt;b&gt;6060&lt;/b&gt;" << "6060";
        QTest::newRow("nearest") << "" << "订单 88776655 已发货。验证码 1357" << "1357";
    }
    void codes() {
        QFETCH(QString, summary);
        QFETCH(QString, body);
        QFETCH(QString, code);
        const auto otp = findOtp(summary, body);
        QVERIFY2(otp.has_value(), qPrintable(body));
        QCOMPARE(otp->code, code);
    }

    void notCodes_data() {
        QTest::addColumn<QString>("summary");
        QTest::addColumn<QString>("body");
        QTest::newRow("no keyword") << "妈妈" << "晚上 1830 回家吃饭吗";
        QTest::newRow("chat") << "张三" << "明天 9 点开会";
        QTest::newRow("price") << "账单" << "验证码服务费 ¥1200";
        QTest::newRow("year") << "" << "验证码将于 2026-12-31 过期";
        QTest::newRow("time") << "" << "code review at 14:30";
        QTest::newRow("phone") << "" << "验证码已发送至 13812345678";
        QTest::newRow("barcode") << "" << "barcode 5566 scanned";
        QTest::newRow("word") << "" << "Your Code Review is ready";
        QTest::newRow("far") << "" << "验证码说明：本消息很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长的末尾数字 6633";
    }
    void notCodes() {
        QFETCH(QString, summary);
        QFETCH(QString, body);
        const auto otp = findOtp(summary, body);
        QVERIFY2(!otp.has_value(), qPrintable(otp ? otp->code : QString()));
    }

    void masks() {
        // 岛仔 mail_privacy.rs: six bullets whatever the code, so not even its length or first digit shows
        QCOMPARE(island::maskOtp("482910"), QString("••••••"));
        QCOMPARE(island::maskOtp("7741"), QString("••••••"));
        QCOMPARE(island::maskIn("验证码 482910，勿泄露", "482910"), QString("验证码 ••••••，勿泄露"));
        QCOMPARE(island::plainText("<a href=\"x\">Hi</a>&amp;\n  there"), QString("Hi & there"));
    }

    void countsPerApp() {
        NoticeBook book;
        book.add(notice(1, "wechat", 100));
        book.add(notice(2, "qq", 200));
        book.add(notice(3, "wechat", 300, "妈妈"));
        QCOMPARE(book.unread(), 3);
        const auto groups = book.groups();
        QCOMPARE(groups.size(), 2);
        QCOMPARE(groups[0].app, QString("wechat")); // newest app first
        QCOMPARE(groups[0].notices.size(), 2);
        QCOMPARE(groups[0].notices[0].summary, QString("妈妈")); // newest first inside the app
        QCOMPARE(groups[1].app, QString("qq"));
    }

    void replaceDoesNotCountTwice() {
        NoticeBook book;
        book.add(notice(5, "telegram", 100, "1 new message"));
        book.add(notice(5, "telegram", 200, "2 new messages"), 5);
        QCOMPARE(book.unread(), 1);
        QCOMPARE(book.groups()[0].notices[0].summary, QString("2 new messages"));
    }

    void readWhenDismissedNotWhenExpired() {
        NoticeBook book;
        book.add(notice(1, "qq", 100));
        book.add(notice(2, "qq", 200));
        QVERIFY(!book.closed(1, 1)); // the popup timed out: still unread
        QCOMPARE(book.unread(), 2);
        QVERIFY(book.closed(1, 2)); // dismissed by the user
        QVERIFY(book.invoked(2));   // clicked in the popup
        QVERIFY(book.isEmpty());
        QVERIFY(!book.closed(42, 3)); // unknown id
    }

    void clearOneApp() {
        NoticeBook book;
        book.add(notice(1, "qq", 100));
        book.add(notice(2, "thunderbird", 200));
        QVERIFY(book.clear("qq"));
        QCOMPARE(book.unread(), 1);
        QVERIFY(!book.clear("qq"));
        QVERIFY(book.clearAll());
        QVERIFY(!book.clearAll());
    }

    void keepsAtMostKeep() {
        NoticeBook book;
        for (int i = 1; i <= NoticeBook::kKeep + 5; ++i)
            book.add(notice(quint32(i), "spam", i));
        QCOMPARE(book.unread(), NoticeBook::kKeep);
    }

    void inboxCardShape() {
        NoticeBook book;
        QVERIFY(!island::inboxCard(book, false).has_value());
        for (int i = 1; i <= 4; ++i)
            book.add(notice(quint32(i), "wechat", 100 + i, QString("m%1").arg(i)));
        book.add(notice(9, "qq", 50));
        auto card = island::inboxCard(book, false, 3);
        QVERIFY(card.has_value());
        QCOMPARE(card->id, QString("notify/inbox"));
        QCOMPARE(card->kind, QString("notify"));
        QCOMPARE(card->value, QString("5"));
        QCOMPARE(card->title, QString("WECHAT"));
        QCOMPARE(card->icon, QString("app:wechat"));
        QCOMPARE(card->subtitle, QString("m4"));
        QCOMPARE(card->items.size(), 2);
        const auto wechat = card->items[0].toMap();
        QCOMPARE(wechat.value("unread").toInt(), 4);
        const auto rows = wechat.value("rows").toList();
        QCOMPARE(rows.size(), 3);
        QCOMPARE(rows[0].toMap().value("summary").toString(), QString("m4"));
        QVERIFY(rows[0].toMap().value("body").toString().isEmpty()); // body hidden by default
        QVERIFY(card->detail.value("bodyHidden").toBool()); // and the page is told so
        card = island::inboxCard(book, true, 3);
        QCOMPARE(card->items[0].toMap().value("rows").toList()[0].toMap().value("body").toString(), QString("body of m4"));
        QCOMPARE(card->toVariantMap().value("items").toList().size(), 2);
        QVERIFY(!card->detail.value("bodyHidden").toBool());
    }

    // #z3: 显示通知正文 off (the default) — the banner tells that something came, never what (岛仔 notification_preview)
    void bannerRespectsShowBody() {
        island::Banner b;
        b.notice = notice(9, "wechat", 10, "妈妈");
        b.notice.body = QStringLiteral("晚上回家吃饭吗");
        b.rich = QStringLiteral("晚上回家<b>吃饭</b>吗");
        const auto hidden = island::bannerCard(b, 0, false);
        QCOMPARE(hidden.title, QString("WECHAT"));
        QVERIFY(hidden.subtitle.isEmpty()); // not even who sent it
        QCOMPARE(hidden.value, QString("有新消息"));
        QVERIFY(hidden.detail.value("image").toString().isEmpty());
        QVERIFY(hidden.detail.value("rich").toString().isEmpty());
        QVERIFY(hidden.detail.value("bodyHidden").toBool());
        QVERIFY(!hidden.value.contains("吃饭"));
        const auto shown = island::bannerCard(b, 2, true);
        QCOMPARE(shown.subtitle, QString("妈妈"));
        QCOMPARE(shown.value, QString("晚上回家吃饭吗"));
        QCOMPARE(shown.detail.value("rich").toString(), QString("晚上回家<b>吃饭</b>吗"));
        QVERIFY(!shown.detail.value("bodyHidden").toBool());
        QCOMPARE(shown.detail.value("queued").toInt(), 2);
    }
    void otpCardShape() {
        const Notice from = notice(3, "wechat", 10, "验证码 ••••••");
        auto c = island::otpCard({"482910"}, from, false);
        QCOMPARE(c.id, QString("notify/otp"));
        QCOMPARE(c.kind, QString("otp"));
        QCOMPARE(c.value, QString("482910"));
        QCOMPARE(c.urgency, 2);
        QVERIFY(!c.active);
        QVERIFY(!c.detail.contains("hideSec")); // no countdown unless it hides itself
        QCOMPARE(c.actions.last().id, QString("copy"));
        QCOMPARE(c.actions.last().style, QString("primary"));
        c = island::otpCard({"482910"}, from, true, 60);
        QVERIFY(c.active);
        QCOMPARE(c.detail.value("hideSec").toInt(), 60);
        QCOMPARE(c.actions.last().label, QString("已复制"));
    }
};

QTEST_GUILESS_MAIN(TstNotify)
#include "tst_notify.moc"
