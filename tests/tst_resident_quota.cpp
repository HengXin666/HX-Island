// The resident bar's AI quota rings never log a QML TypeError (#158): the owner's journal showed
// "ResidentBar.qml:249: TypeError: Cannot read property 'slot' of null" three times (one per ring) whenever the bell
// rang (quotas -> [] for 4.5 s) or a quota refresh changed the account count. The real IslandSurface over a real
// ProviderHub, 置物架 and the optional pages off as on the owner's machine: starting up, quota refreshes, the bell
// ringing and stopping must not print a single TypeError, and the ring delegates must survive all of it.
#include <QPointer>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QtTest>

#include "core/provider_hub.h"
#include "fake_provider.h"
#include "ui/page_focus.h"

using namespace island;

namespace {
// one quota card, one item per account (aiquota_parse.h QuotaSource::toVariantMap): name, provider, windows{used}
Card quota(qint64 at, const QList<QPair<QString, QList<double>>> &accounts) {
    Card c = makeCard(QStringLiteral("aiquota/all"), 0, at);
    c.kind = QStringLiteral("quota");
    c.progress = 0.5;
    QVariantList items;
    for (const auto &[provider, used] : accounts) {
        QVariantList windows;
        for (double u : used)
            windows.append(QVariantMap{{QStringLiteral("used"), u}});
        items.append(QVariantMap{{QStringLiteral("provider"), provider}, {QStringLiteral("name"), provider},
                                 {QStringLiteral("windows"), windows}});
    }
    c.items = items;
    return c;
}

Card unread(qint64 at, int n) {
    Card c = makeCard(QStringLiteral("notify/apps"), 0, at);
    c.kind = QStringLiteral("notify");
    c.value = QString::number(n);
    return c;
}

int quotaCount(QQuickItem *bar) { return bar->property("quotas").toList().size(); }

QQuickItem *find(QQuickItem *root, const QString &name) {
    if (!root)
        return nullptr;
    if (root->objectName() == name)
        return root;
    for (QQuickItem *c : root->childItems())
        if (QQuickItem *f = find(c, name))
            return f;
    return nullptr;
}
} // namespace

class TstResidentQuota : public QObject {
    Q_OBJECT
private slots:
    void init() {
        // any script error in any QML file fails the test, not only the one at ResidentBar.qml:249
        QTest::failOnWarning(QRegularExpression(QStringLiteral("(TypeError|ReferenceError|Cannot read property)")));
    }

    void startupBellAndRefreshLogNoTypeError() {
        QTemporaryDir dir;
        ProviderHub hub;
        auto *quotas = new FakeProvider(QStringLiteral("aiquota"));
        auto *notify = new FakeProvider(QStringLiteral("notify"));
        hub.addProvider(quotas);
        hub.addProvider(notify);
        // the owner's set-up: 置物架 off (#154/#155), the optional pages off, 邮件 (the bell) and AI 额度 on
        hub.setPagesEnabled({{QStringLiteral("shelf"), false}, {QStringLiteral("performance"), false},
                             {QStringLiteral("wireless"), false}, {QStringLiteral("mail"), true},
                             {QStringLiteral("quota"), true}});
        quotas->set({quota(100, {{"claude", {0.2, 0.5}}, {"codex", {0.7}}, {"kimi", {0.1, 0.9}}})});
        notify->set({unread(100, 1)});
        PageFocus pager(dir.filePath(QStringLiteral("pager.conf")));
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        view.setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(&hub)},
                                   {QStringLiteral("pager"), QVariant::fromValue<QObject *>(&pager)}});
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(480, 200);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        QVERIFY2(island, qPrintable(view.errors().isEmpty() ? QString() : view.errors().first().toString()));
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QQuickItem *bar = find(island, QStringLiteral("residentBar"));
        QVERIFY(bar);
        QTRY_COMPARE(quotaCount(bar), 3);
        QTest::qWait(300); // startup settles: the journal's errors came in the first seconds too

        // a new unread notification: the bell rings and the quota rings leave the bar for its 4.5 s
        notify->set({unread(200, 2)});
        QTRY_VERIFY(island->property("bellOn").toBool());
        QCOMPARE(quotaCount(bar), 0);
        QTest::qWait(100);
        island->setProperty("bellOn", false); // what bellTimer does 4.5 s later
        QTRY_COMPARE(quotaCount(bar), 3);
        QTest::qWait(100);

        // quota refreshes: a new array every time, an account leaving and coming back
        quotas->set({quota(300, {{"claude", {0.3, 0.5}}, {"codex", {0.8}}})});
        QTRY_COMPARE(quotaCount(bar), 2);
        QTest::qWait(50);
        quotas->set({quota(400, {{"claude", {0.4, 0.6}}, {"codex", {0.8}}, {"kimi", {0.2, 0.9}}, {"glm", {0.5}}})});
        QTRY_COMPARE(quotaCount(bar), 4);
        QTest::qWait(50);
        quotas->set({});
        QTRY_COMPARE(quotaCount(bar), 0);
        QTest::qWait(100);
    }

    // ResidentBar alone, shown and animating as on the owner's screen: after the quotas change, its slots ride the
    // spring for a few frames (FrameAnimation), so every ring binding on bar.cx re-evaluates while the released
    // delegates of a `model: bar.quotas` Repeater were still waiting for their deferred delete.
    void residentBarShownThroughQuotaChanges() {
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        auto acct = [](const QString &p, QVariantList rem) {
            return QVariantMap{{QStringLiteral("provider"), p}, {QStringLiteral("remaining"), rem}};
        };
        const QVariantList three{acct("claude", {80, 50}), acct("codex", {30}), acct("kimi", {90, 10})};
        view.setInitialProperties({{QStringLiteral("clock"), QStringLiteral("09:41")},
                                   {QStringLiteral("battery"), QVariantMap{{QStringLiteral("pct"), 80}, {QStringLiteral("charging"), false}}},
                                   {QStringLiteral("quotas"), three}});
        view.resize(480, 30);
        view.loadFromModule("IslandUi", "ResidentBar");
        QQuickItem *bar = view.rootObject();
        QVERIFY2(bar, qPrintable(view.errors().isEmpty() ? QString() : view.errors().first().toString()));
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTest::qWait(200);
        const QList<QVariantList> steps{
            {},                                                        // the bell rings: no rings for 4.5 s
            three,                                                     // it stops
            {acct("claude", {70, 40}), acct("codex", {20})},           // a refresh, one account fewer
            {acct("claude", {60, 30}), acct("codex", {20}), acct("kimi", {80, 5}), acct("glm", {50})}, // one more
            {acct("claude", {60, 30}), acct("codex", {20}), acct("kimi", {80, 5}), acct("glm", {50})}, // same, new array
            {}};
        for (const auto &q : steps) {
            bar->setProperty("quotas", q);
            QTest::qWait(250); // the spring's frames
        }
    }
};

QTEST_MAIN(TstResidentQuota)
#include "tst_resident_quota.moc"
