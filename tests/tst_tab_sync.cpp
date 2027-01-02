// The expanded island's page dots and its page stay in sync (the owner saw one page marked over another page's
// content): the real IslandSurface over a real ProviderHub. 岛仔's 1:1 frame shows every page in the page order with
// ‹ › and one dot per page; while the hub re-sorts, adds and drops cards, the ring keeps the page order, exactly one
// dot is current and it is the page shown, and the page shows its own card; tapping each dot shows that page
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
// a card on one 岛仔 page each (island.js daozaiPages: focus, health, quota, calendar, weather)
Card onPage(const QString &id, const QString &kind, qint64 at) {
    Card c = makeCard(id, 0, at);
    c.kind = kind;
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

    QHash<QString, QString> kindOf;
    QStringList firstRing;

    // the ring keeps the page order, one dot per page and exactly one current (the page shown), the page's card is
    // its own (a card-less "dz:<key>" page has none)
    QString check(QQuickItem *island) {
        QQuickItem *view = find(island, QStringLiteral("expandedView"));
        if (!view)
            return QStringLiteral("no expanded view");
        const QString shown = view->property("shownId").toString();
        const QStringList ring = view->property("ring").toStringList();
        if (!ring.contains(shown))
            return QStringLiteral("page %1 is not in the ring").arg(shown);
        QStringList pages; // the ring as pages: a card stands for its page
        for (const QString &id : ring)
            pages << (id.startsWith(QLatin1String("dz:")) ? id : QStringLiteral("card:") + kindOf.value(id));
        if (!firstRing.isEmpty() && pages != firstRing)
            return QStringLiteral("the ring moved: %1").arg(pages.join(u' '));
        QList<QQuickItem *> dots;
        collect(view, QStringLiteral("pageDot"), dots);
        if (dots.size() != ring.size())
            return QStringLiteral("%1 dots for %2 pages").arg(dots.size()).arg(ring.size());
        int current = 0;
        for (QQuickItem *d : dots)
            if (d->property("current").toBool()) {
                ++current;
                if (d->property("modelData").toString() != shown)
                    return QStringLiteral("dot %1 is current, page %2 is shown").arg(d->property("modelData").toString(), shown);
            }
        if (current != 1)
            return QStringLiteral("%1 dots current").arg(current);
        const QVariant v = view->property("card");
        auto field = [&](const char *k) {
            if (QObject *o = v.value<QObject *>())
                return o->property(k).toString();
            return v.toMap().value(QString::fromLatin1(k)).toString();
        };
        if (shown.startsWith(QLatin1String("dz:")))
            return field("id").isEmpty() ? QString() : QStringLiteral("card-less page %1 shows card %2").arg(shown, field("id"));
        if (field("id") != shown)
            return QStringLiteral("page %1 shows card %2").arg(shown, field("id"));
        if (field("value") != shown)
            return QStringLiteral("page %1 shows the values of %2").arg(shown, field("value"));
        return {};
    }

private slots:
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral("Binding loop"))); }

    void dotsPagesAndCardsStayInSync() {
        QTemporaryDir dir;
        ProviderHub hub;
        auto *fake = new FakeProvider(QStringLiteral("fake"));
        hub.addProvider(fake);
        kindOf = {{QStringLiteral("fake/focus"), QStringLiteral("progress")}, {QStringLiteral("fake/water"), QStringLiteral("reminder")},
                  {QStringLiteral("fake/quota"), QStringLiteral("quota")}, {QStringLiteral("fake/agenda"), QStringLiteral("agenda")},
                  {QStringLiteral("fake/weather"), QStringLiteral("weather")}};
        auto all = [&](qint64 base, const QStringList &order) {
            QList<Card> l;
            for (int i = 0; i < order.size(); ++i)
                l << onPage(order.at(i), kindOf.value(order.at(i)), base - i);
            return l;
        };
        const QStringList ids = {"fake/weather", "fake/quota", "fake/focus", "fake/agenda", "fake/water"};
        fake->set(all(1000, ids));
        PageFocus pager(dir.filePath(QStringLiteral("pager.conf")));
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        view.setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(&hub)},
                                   {QStringLiteral("pager"), QVariant::fromValue<QObject *>(&pager)},
                                   {QStringLiteral("settings"), QVariantMap{{QStringLiteral("hoverHoldMs"), 300}}}});
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(480, 640);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        QVERIFY(island);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));

        firstRing.clear();
        for (int round = 0; round < 3; ++round) {
            QTest::mouseMove(&view, QPoint(240, 620));
            QTest::mouseMove(&view, QPoint(240, 2));
            QVERIFY(QTest::qWaitFor([&] { return island->property("shown").toString() == QLatin1String("expanded"); }, 3000));
            QTest::qWait(300);
            QCOMPARE(check(island), QString());
            QQuickItem *ev = find(island, QStringLiteral("expandedView"));
            if (firstRing.isEmpty()) { // 岛仔's order: 专注 健康 … AI 额度 日程 天气 …, each card on its own page
                const QStringList ring = ev->property("ring").toStringList();
                for (const QString &id : ids)
                    QVERIFY2(ring.contains(id), qPrintable(id));
                QVERIFY(ring.indexOf("fake/focus") < ring.indexOf("fake/water"));
                QVERIFY(ring.indexOf("fake/quota") < ring.indexOf("fake/agenda"));
                QVERIFY(ring.indexOf("fake/agenda") < ring.indexOf("fake/weather"));
                for (const QString &id : ring)
                    firstRing << (id.startsWith(QLatin1String("dz:")) ? id : QStringLiteral("card:") + kindOf.value(id));
            }

            // the hub re-sorts every tick (updatedAt), as the owner's providers do
            for (int tick = 0; tick < 6; ++tick) {
                QStringList o = ids;
                std::rotate(o.begin(), o.begin() + (tick * 2 + round) % o.size(), o.end());
                fake->set(all(2000 + 100 * tick + 1000 * round, o));
                QTest::qWait(30);
                QCOMPARE(check(island), QString());
            }
            // tap every dot: that page is shown
            for (const QString &id : ev->property("ring").toStringList()) {
                QMetaObject::invokeMethod(ev, "pageRequested", Q_ARG(QString, id));
                QTest::qWait(30);
                QCOMPARE(ev->property("shownId").toString(), id);
                QCOMPARE(check(island), QString());
                fake->set(all(9000 + 10 * round, QStringList(ids.crbegin(), ids.crend())));
                QTest::qWait(30);
                QCOMPARE(check(island), QString());
            }
            QTest::mouseMove(&view, QPoint(240, 630));
            QVERIFY(QTest::qWaitFor([&] { return island->property("shown").toString() != QLatin1String("expanded"); }, 3000));
            fake->set(all(20000 + round, {"fake/agenda", "fake/water", "fake/weather", "fake/focus", "fake/quota"}));
            QTest::qWait(50);
        }
    }

    // a turn does not rebuild the page (#54): each page is made once and kept while the island is open; the page left
    // is hidden, not destroyed, and shows its own card again when it comes back
    void switchingKeepsPages() {
        ProviderHub hub;
        auto *fake = new FakeProvider(QStringLiteral("fake"));
        hub.addProvider(fake);
        fake->set({onPage("fake/weather", "weather", 5), onPage("fake/quota", "quota", 4), onPage("fake/focus", "progress", 3),
                   onPage("fake/agenda", "agenda", 2), onPage("fake/water", "reminder", 1)});
        QTemporaryDir dir;
        PageFocus pager(dir.filePath(QStringLiteral("pager.conf")));
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        view.setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(&hub)},
                                   {QStringLiteral("pager"), QVariant::fromValue<QObject *>(&pager)},
                                   {QStringLiteral("settings"), QVariantMap{{QStringLiteral("hoverHoldMs"), 300}}}});
        view.resize(480, 640);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        QVERIFY(island);
        island->setProperty("forcedState", QStringLiteral("expanded"));
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(QTest::qWaitFor([&] { return find(island, QStringLiteral("expandedView")) != nullptr; }, 2000));
        QQuickItem *ev = find(island, QStringLiteral("expandedView"));
        const QStringList ring = ev->property("ring").toStringList();
        QVERIFY(ring.size() > 3);
        auto shownPage = [&]() -> QQuickItem * {
            QList<QQuickItem *> hosts;
            collect(ev, QStringLiteral("pageContent"), hosts);
            if (hosts.size() != 1)
                return nullptr;
            return qobject_cast<QQuickItem *>(hosts.first()->property("item").value<QObject *>());
        };
        auto cardId = [](QQuickItem *page) {
            const QVariant v = page->property("card");
            if (QObject *o = v.value<QObject *>())
                return o->property("id").toString();
            return v.toMap().value(QStringLiteral("id")).toString();
        };
        QHash<QString, QPointer<QQuickItem>> made;
        for (int round = 0; round < 2; ++round)
            for (const QString &id : ring) {
                QMetaObject::invokeMethod(ev, "pageRequested", Q_ARG(QString, id));
                QVERIFY(QTest::qWaitFor([&] { return ev->property("shownId").toString() == id; }, 1000));
                QTest::qWait(round ? 10 : 60);
                QQuickItem *page = shownPage();
                QVERIFY2(page, qPrintable(id));
                QVERIFY(page->isVisible());
                if (!id.startsWith(QLatin1String("dz:")))
                    QCOMPARE(cardId(page), id);
                if (round == 0)
                    made.insert(id, page);
                else
                    QVERIFY2(made.value(id) == page, qPrintable(QStringLiteral("page %1 was rebuilt").arg(id)));
                QList<QQuickItem *> kept;
                collect(ev, QStringLiteral("pageKept"), kept);
                for (QQuickItem *k : kept)
                    QVERIFY2(!k->isVisible(), "a hidden page is still visible");
            }
        for (const auto &p : std::as_const(made))
            QVERIFY2(p, "a kept page was destroyed while open");
    }

    // the old glyph-tab header is hidden in the 1:1 frame: no glyph of it takes a tap or draws
    void noGlyphTabs() {
        ProviderHub hub;
        auto *fake = new FakeProvider(QStringLiteral("fake"));
        hub.addProvider(fake);
        fake->set({onPage("fake/a", "weather", 1), onPage("fake/b", "quota", 2)});
        QTemporaryDir dir;
        PageFocus pager(dir.filePath(QStringLiteral("pager.conf")));
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        view.setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(&hub)},
                                   {QStringLiteral("pager"), QVariant::fromValue<QObject *>(&pager)},
                                   {QStringLiteral("settings"), QVariantMap{{QStringLiteral("hoverHoldMs"), 300}}}});
        view.resize(480, 640);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        island->setProperty("forcedState", QStringLiteral("expanded"));
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(QTest::qWaitFor([&] { return find(island, QStringLiteral("expandedView")) != nullptr; }, 2000));
        QList<QQuickItem *> glyphs;
        collect(island, QStringLiteral("pageGlyph"), glyphs);
        for (QQuickItem *g : glyphs)
            QVERIFY(!g->isVisible());
        QList<QQuickItem *> dots;
        collect(island, QStringLiteral("pageDot"), dots);
        QVERIFY(dots.size() > 1);
    }
};

QTEST_MAIN(TstTabSync)
#include "tst_tab_sync.moc"
