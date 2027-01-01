// The expanded island's page dots and its page stay in sync (the owner saw a tab over the wrong page; HX-Island#80
// replaced the glyph row with 岛仔's dots): the real IslandSurface over a real ProviderHub. While the hub re-sorts,
// adds and drops cards, there is one dot per page of config `pages`, exactly one is current and it is the page
// shown, and the page shows the stop's own card; flipping to every stop shows it. A transient activity (a code)
// is its own small island: no frame, no dot (HX-Island#80 p7)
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
Card stat(const QString &id, const QString &icon, qint64 at, int urgency = 0) {
    Card c = makeCard(id, urgency, at);
    c.kind = QStringLiteral("stat");
    c.icon = icon;
    c.value = id;
    return c;
}

void collect(QQuickItem *root, const QString &name, QList<QQuickItem *> &out) {
    if (!root)
        return;
    if (root->objectName() == name)
        out.append(root);
    for (QQuickItem *c : root->childItems())
        collect(c, name, out);
}

QQuickItem *find(QQuickItem *root, const QString &name) {
    QList<QQuickItem *> l;
    collect(root, name, l);
    return l.value(0);
}
} // namespace

class TstTabSync : public QObject {
    Q_OBJECT

    // one dot per page, exactly one current and it is the page of the stop shown; the page shows the stop's card
    QString check(QQuickItem *island, int pages) {
        QQuickItem *view = find(island, QStringLiteral("expandedView"));
        if (!view)
            return QStringLiteral("no expanded view");
        const QString shown = view->property("shownId").toString();
        const QString key = view->property("shownKey").toString();
        QList<QQuickItem *> dots;
        collect(view, QStringLiteral("pageDot"), dots);
        if (dots.size() != pages)
            return QStringLiteral("%1 dots for %2 pages").arg(dots.size()).arg(pages);
        int current = 0;
        for (QQuickItem *d : dots) {
            if (d->property("current").toBool()) {
                ++current;
                if (d->property("modelData").toString() != key)
                    return QStringLiteral("dot %1 is current, page %2 is shown").arg(d->property("modelData").toString(), key);
            }
        }
        if (current != 1)
            return QStringLiteral("%1 dots current").arg(current);
        if (shown.startsWith(QLatin1String("page:")))
            return {};
        const QVariant v = view->property("card");
        auto field = [&](const char *k) {
            if (QObject *o = v.value<QObject *>())
                return o->property(k).toString();
            return v.toMap().value(QString::fromLatin1(k)).toString();
        };
        if (field("id") != shown)
            return QStringLiteral("page %1 shows card %2").arg(shown, field("id"));
        if (field("value") != shown)
            return QStringLiteral("page %1 shows the values of %2").arg(shown, field("value"));
        return {};
    }
    static QStringList stops(QQuickItem *view) {
        QStringList out;
        for (const QVariant &e : view->property("ring").toList())
            out << e.toMap().value(QStringLiteral("id")).toString();
        return out;
    }

private slots:
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral("Binding loop"))); }

    void dotsPagesAndCardsStayInSync() {
        QTemporaryDir dir;
        ProviderHub hub;
        auto *fake = new FakeProvider(QStringLiteral("fake"));
        hub.addProvider(fake);
        const QHash<QString, QString> iconOf = {{QStringLiteral("fake/tokei"), QStringLiteral("clock")}, {QStringLiteral("fake/webx"), QStringLiteral("server")},
                  {QStringLiteral("fake/speed"), QStringLiteral("gauge")}, {QStringLiteral("fake/top"), QStringLiteral("activity")},
                  {QStringLiteral("fake/net"), QStringLiteral("arrow-up-down")}, {QStringLiteral("fake/hako"), QStringLiteral("hard-drive")}};
        auto all = [&](qint64 base, const QStringList &order) {
            QList<Card> l;
            for (int i = 0; i < order.size(); ++i)
                l << stat(order.at(i), iconOf.value(order.at(i)), base - i);
            return l;
        };
        const QStringList ids = {"fake/tokei", "fake/hako", "fake/webx", "fake/speed", "fake/top", "fake/net"};
        fake->set(all(1000, ids));
        PageFocus pager(dir.filePath(QStringLiteral("pager.conf")));
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        view.setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(&hub)},
                                   {QStringLiteral("pager"), QVariant::fromValue<QObject *>(&pager)},
                                   {QStringLiteral("settings"), QVariantMap{{QStringLiteral("hoverHoldMs"), 300}}}});
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(640, 640);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        QVERIFY(island);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        const int pages = hub.pages().size();
        QCOMPARE(pages, 7);

        for (int round = 0; round < 3; ++round) {
            QTest::mouseMove(&view, QPoint(320, 620));
            QTest::mouseMove(&view, QPoint(320, 2));
            QVERIFY(QTest::qWaitFor([&] { return island->property("shown").toString() == QLatin1String("expanded"); }, 3000));
            QTest::qWait(300);
            QCOMPARE(check(island, pages), QString());

            // the hub re-sorts every tick (updatedAt), as the owner's net / top / tokei cards do
            for (int tick = 0; tick < 6; ++tick) {
                QStringList o = ids;
                std::rotate(o.begin(), o.begin() + (tick * 2 + round) % o.size(), o.end());
                fake->set(all(2000 + 100 * tick + 1000 * round, o));
                QTest::qWait(30);
                QCOMPARE(check(island, pages), QString());
            }
            // flip to every stop: the six stats are the one 系统性能 stop, the other pages show their empty state
            QQuickItem *ev = find(island, QStringLiteral("expandedView"));
            const QStringList ring = stops(ev);
            QCOMPARE(ring.size(), pages);
            for (const QString &id : ring) {
                QMetaObject::invokeMethod(ev, "pageRequested", Q_ARG(QString, id));
                QTest::qWait(30);
                QCOMPARE(ev->property("shownId").toString(), id);
                QCOMPARE(check(island, pages), QString());
                fake->set(all(9000 + 10 * round, QStringList(ids.crbegin(), ids.crend())));
                QTest::qWait(30);
                QCOMPARE(check(island, pages), QString());
            }
            // the arrows go round the ring
            const QString before = ev->property("shownId").toString();
            QMetaObject::invokeMethod(ev, "step", Q_ARG(QVariant, 1));
            QTest::qWait(30);
            QCOMPARE(ev->property("shownId").toString(), ring.first());
            QMetaObject::invokeMethod(ev, "step", Q_ARG(QVariant, -1));
            QTest::qWait(30);
            QCOMPARE(ev->property("shownId").toString(), before);
            QTest::mouseMove(&view, QPoint(320, 630));
            QVERIFY(QTest::qWaitFor([&] { return island->property("shown").toString() != QLatin1String("expanded"); }, 3000));
            // a card leaving and coming back between openings, re-sorted
            fake->set(all(20000 + round, {"fake/net", "fake/top", "fake/tokei", "fake/webx", "fake/hako", "fake/speed"}));
            QTest::qWait(50);
        }
    }

    // the dots follow config `pages`; the island is 520 wide; a code is its own small island, without a dot
    void dotsFollowConfigAndTransientsHaveNone() {
        ProviderHub hub;
        auto *fake = new FakeProvider(QStringLiteral("fake"));
        hub.addProvider(fake);
        fake->set({stat("fake/a", "clock", 1), stat("fake/b", "server", 2)});
        hub.setPages({QStringLiteral("focus"), QStringLiteral("stat"), QStringLiteral("tray")});
        QTemporaryDir dir;
        PageFocus pager(dir.filePath(QStringLiteral("pager.conf")));
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        view.setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(&hub)},
                                   {QStringLiteral("pager"), QVariant::fromValue<QObject *>(&pager)},
                                   {QStringLiteral("settings"), QVariantMap{{QStringLiteral("hoverHoldMs"), 300}}}});
        view.resize(640, 640);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        island->setProperty("forcedState", QStringLiteral("expanded"));
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QQuickItem *ev = nullptr;
        QVERIFY(QTest::qWaitFor([&] { return (ev = find(island, QStringLiteral("expandedView"))) != nullptr; }, 2000));
        QCOMPARE(check(island, 3), QString());
        QCOMPARE(ev->implicitWidth(), 520.0);
        QVERIFY(ev->implicitHeight() >= 176.0); // 176 once every page fits its 110 px (page lanes)
        QVERIFY2(!find(island, QStringLiteral("pageGlyph")), "the icon tab row is gone");

        Card code = makeCard(QStringLiteral("fake/otp"), 1, 5);
        code.kind = QStringLiteral("otp");
        code.value = QStringLiteral("482910");
        fake->set({stat("fake/a", "clock", 1), stat("fake/b", "server", 2), code});
        QTRY_COMPARE(ev->property("shownId").toString(), QStringLiteral("focus"));
        // 岛仔's notices: the code is its own small island, no top bar, no name, no arrows, no dots
        QTRY_VERIFY(ev->property("solo").toBool());
        QVERIFY2(ev->implicitWidth() < 520.0, "a transient activity kept the 520 frame");
        QQuickItem *nav = find(island, QStringLiteral("pageNav"));
        QVERIFY(nav);
        QVERIFY2(!nav->isVisible(), "the frame's title, arrows and dots show over a transient activity");
        QList<QQuickItem *> dots;
        collect(ev, QStringLiteral("pageDot"), dots);
        QCOMPARE(dots.size(), 3);
        for (QQuickItem *d : dots)
            QVERIFY2(!d->property("current").toBool(), "a transient activity took a dot");
        // flipping puts it aside, back on the page under it
        QMetaObject::invokeMethod(ev, "step", Q_ARG(QVariant, 1));
        QTRY_VERIFY(ev->property("shownId").toString() != QLatin1String("focus"));
        QCOMPARE(check(island, 3), QString());
        QTRY_COMPARE(ev->implicitWidth(), 520.0);
        QVERIFY(nav->isVisible());
    }
};

QTEST_MAIN(TstTabSync)
#include "tst_tab_sync.moc"
