// The expanded island's page dots and its page stay in sync (the owner saw one page marked over another page's
// content): the real IslandSurface over a real ProviderHub. 岛仔's 1:1 frame shows every page in the page order with
// ‹ › and one dot per page; while the hub re-sorts, adds and drops cards, the ring keeps the page order, exactly one
// dot is current and it is the page shown, and the page shows its own card; tapping each dot shows that page
#include <QPointer>
#include <QQmlContext>
#include <QQmlEngine>
#include <QDir>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QtTest>

#include "core/provider_hub.h"
#include "core/tray_model.h"
#include "fake_provider.h"
#include "ui/page_focus.h"
#include "ui/page_registry.h"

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

    // #174: the owner's page set (~/.config/hx-island/config.json: 日程 / 专注 / AI 额度 / 待办 off, 置物架 and 系统性能
    // off by default) with the real PageRegistry, his HX apps (HX-Tokei, HX-Pxy, HX-Hako, HX-webx), a player, the
    // inbox, the weather and the agenda card, but no wireless device and no timeisland card. Every page that is on is in
    // the ring whether it has content or not (健康, 时光岛 and 无线设备 have none); turning through it forwards and back,
    // twice each way, shows exactly one page host at a time, the host of that page's own slot, a page that loaded (无线设备
    // imported "../dzwheel.js", which the flattened module does not have: a black page) and never the HX 应用 page (the
    // HX-Pxy card) together with the tray
    void cyclingShowsEachPageAlone() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("\\[page\\] missing|unavailable|No such file")));
        ProviderHub hub;
        hub.setPagesEnabled({{QStringLiteral("calendar"), false}, {QStringLiteral("focus"), false},
                             {QStringLiteral("quota"), false}, {QStringLiteral("tasks"), false}});
        auto *fake = new FakeProvider(QStringLiteral("fake"));
        hub.addProvider(fake);
        auto card = [](const QString &id, const QString &kind, qint64 at, const QString &value = {}) {
            Card c = makeCard(id, 0, at);
            c.kind = kind;
            c.value = value.isEmpty() ? id : value;
            return c;
        };
        Card proxy = card(QStringLiteral("pxy/proxy"), QStringLiteral("toggle"), 9, QStringLiteral("系统代理"));
        proxy.active = true;
        Card agenda = card(QStringLiteral("agenda/today"), QStringLiteral("agenda"), 1);
        agenda.detail = {{QStringLiteral("items"), QVariantList{}},
                         {QStringLiteral("water"), QVariantMap{{QStringLiteral("enabled"), true}, {QStringLiteral("goal"), 8}}}};
        fake->set({card(QStringLiteral("dbus:tokei/today"), QStringLiteral("stat"), 10), proxy,
                   card(QStringLiteral("hako/backup"), QStringLiteral("stat"), 8), card(QStringLiteral("webx/services"), QStringLiteral("stat"), 7),
                   card(QStringLiteral("mpris/firefox"), QStringLiteral("media"), 6), card(QStringLiteral("notify/inbox"), QStringLiteral("notify"), 5),
                   card(QStringLiteral("weather/now"), QStringLiteral("weather"), 3, QStringLiteral("12°")), agenda});
        PageRegistry registry;
        registry.setHub(&hub);
        QCOMPARE(registry.visiblePages(),
                 QStringList({"hx-apps", "music", "health", "mail", "weather", "time-island", "wireless"}));
        TrayModel tray;
        tray.setHosting(true);
        for (const char *id : {"hx-pxy-client", "fcitx", "chrome_status_icon_1"}) {
            TrayItem t;
            t.key = t.id = t.title = QString::fromLatin1(id);
            t.look = QStringLiteral("glyph:circle");
            tray.upsert(t);
        }
        QTemporaryDir dir;
        PageFocus pager(dir.filePath(QStringLiteral("pager.conf")));
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        view.rootContext()->setContextProperty(QStringLiteral("PageRegistry"), &registry);
        view.setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(&hub)},
                                   {QStringLiteral("pager"), QVariant::fromValue<QObject *>(&pager)},
                                   {QStringLiteral("tray"), QVariant::fromValue<QObject *>(&tray)},
                                   {QStringLiteral("settings"), QVariantMap{{QStringLiteral("hoverHoldMs"), 300}}}});
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(700, 640);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        QVERIFY(island);
        island->setProperty("forcedState", QStringLiteral("expanded"));
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(QTest::qWaitFor([&] { return find(island, QStringLiteral("expandedView")) != nullptr; }, 2000));
        QQuickItem *ev = find(island, QStringLiteral("expandedView"));
        auto slotOf = [&](const QString &id) {
            QVariant r;
            QMetaObject::invokeMethod(ev, "slotFor", Q_RETURN_ARG(QVariant, r), Q_ARG(QVariant, id));
            return r.toInt();
        };
        const QStringList ring = ev->property("ring").toStringList();
        QStringList ringSlots;
        for (const QString &id : ring)
            ringSlots << QString::number(slotOf(id));
        // HX 应用 12, 音乐 0, 健康 2, 邮箱 5, 天气 8, 时光岛 9, 无线设备 11, the tray 98
        QCOMPARE(ringSlots.join(u' '), QStringLiteral("12 0 2 5 8 9 11 98"));
        QQuickItem *body = find(ev, QStringLiteral("pageBody"));
        QVERIFY(body);
        QQuickItem *hostsParent = body->property("contentItem").value<QQuickItem *>();
        QVERIFY(hostsParent);
        // a page's own root, by the slot its host has (pages without an objectName of their own are only counted)
        const QHash<int, QString> rootName{{98, "trayPage"}, {12, "hxAppsPage"}, {2, "healthPage"}, {8, "weatherPage"},
                                           {9, "timeIslandPage"}, {11, "wirelessPage"}};
        auto visibleNamed = [&](const QString &name) {
            QList<QQuickItem *> all, shown;
            collect(island, name, all);
            for (QQuickItem *it : all) {
                bool vis = true;
                for (QQuickItem *p = it; p && vis; p = p->parentItem())
                    vis = p->isVisible() && p->opacity() > 0.001;
                if (vis)
                    shown << it;
            }
            return shown.size();
        };
        const QByteArray shots = qgetenv("HX_PAGE_SHOTS"); // a directory: one shot per turn (CI uploads it)
        if (!shots.isEmpty())
            QDir().mkpath(QString::fromLocal8Bit(shots));
        QHash<QString, QPointer<QQuickItem>> hostOf; // ring id -> the page host it showed
        int shot = 0;
        for (int d : {1, 1, -1, -1})
            for (int n = 0; n < ring.size(); ++n) {
                const QString from = ev->property("shownId").toString();
                const QString to = ring.at(((ring.indexOf(from) + d) % ring.size() + ring.size()) % ring.size());
                QMetaObject::invokeMethod(ev, "step", Q_ARG(QVariant, d));
                QVERIFY2(QTest::qWaitFor([&] { return ev->property("shownId").toString() == to; }, 1000), qPrintable(from + " -> " + to));
                QVERIFY(QTest::qWaitFor([&] { return !ev->property("turning").toBool(); }, 2000));
                QTest::qWait(30);
                const int slot = slotOf(to);
                const QString key = slot == 98 ? QStringLiteral("tray") : QStringLiteral("s:%1").arg(slot);
                QList<QQuickItem *> shown;
                QStringList keys;
                for (QQuickItem *h : hostsParent->childItems()) {
                    const QString k = h->property("key").toString();
                    QVERIFY2(!keys.contains(k), qPrintable(QStringLiteral("two hosts for %1").arg(k)));
                    keys << k;
                    if (h->isVisible())
                        shown << h;
                }
                QVERIFY2(shown.size() == 1, qPrintable(QStringLiteral("%1 draws %2 page hosts").arg(to).arg(shown.size())));
                QQuickItem *host = shown.first();
                QCOMPARE(host->property("key").toString(), key);
                QCOMPARE(host->property("slot").toInt(), slot);
                auto *page = host->property("item").value<QQuickItem *>();
                QVERIFY2(page, qPrintable(to + ": an empty page slot"));
                if (page->inherits("QQuickLoader"))
                    page = page->property("item").value<QQuickItem *>(); // a page loaded by file (namedPage)
                QVERIFY2(page, qPrintable(to + ": its page file did not load (a black page)"));
                QVERIFY2(page->width() > 0 && ev->property("bodyH").toReal() > 0, qPrintable(to + " is empty"));
                if (rootName.contains(slot))
                    QCOMPARE(page->objectName(), rootName.value(slot));
                // the tray page alone: no HX 应用 page (the HX-Pxy card) drawn with it, and the other way round
                QCOMPARE(visibleNamed(QStringLiteral("trayPage")), slot == 98 ? 1 : 0);
                QCOMPARE(visibleNamed(QStringLiteral("hxAppsPage")), slot == 12 ? 1 : 0);
                if (!hostOf.contains(to)) {
                    for (auto it = hostOf.cbegin(); it != hostOf.cend(); ++it)
                        QVERIFY2(it.value() != host, qPrintable(QStringLiteral("%1 shows the page of %2").arg(to, it.key())));
                    hostOf.insert(to, host);
                } else {
                    QVERIFY2(hostOf.value(to) == host, qPrintable(to + " showed another page"));
                }
                if (!shots.isEmpty())
                    view.grabWindow().save(QStringLiteral("%1/cycle-%2-%3.png").arg(QString::fromLocal8Bit(shots)).arg(shot++, 2, 10, QLatin1Char('0'))
                                               .arg(QString(to).replace(QRegularExpression(QStringLiteral("[^a-z0-9]")), QStringLiteral("_"))));
            }
    }

    // #174: 待办 with no todo yet is on the ring and adds the first one on the page itself (the agenda card's answer)
    void firstTodoIsAddedOnItsPage() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("unavailable|\\[page\\] missing|TodoPage.qml.*TypeError")));
        ProviderHub hub;
        auto *fake = new FakeProvider(QStringLiteral("fake"));
        hub.addProvider(fake);
        Card agenda = makeCard(QStringLiteral("agenda/today"), 0, 1);
        agenda.kind = QStringLiteral("agenda");
        agenda.detail = {{QStringLiteral("items"), QVariantList{}}};
        fake->set({agenda});
        PageRegistry registry;
        registry.setHub(&hub);
        QVERIFY(registry.visiblePages().contains(QStringLiteral("tasks")));
        QVERIFY(!registry.hasContent(QStringLiteral("tasks")));
        QTemporaryDir dir;
        PageFocus pager(dir.filePath(QStringLiteral("pager.conf")));
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        view.rootContext()->setContextProperty(QStringLiteral("PageRegistry"), &registry);
        view.setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(&hub)},
                                   {QStringLiteral("pager"), QVariant::fromValue<QObject *>(&pager)},
                                   {QStringLiteral("settings"), QVariantMap{{QStringLiteral("hoverHoldMs"), 300}}}});
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(700, 640);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        QVERIFY(island);
        island->setProperty("forcedState", QStringLiteral("expanded"));
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(QTest::qWaitFor([&] { return find(island, QStringLiteral("expandedView")) != nullptr; }, 2000));
        QQuickItem *ev = find(island, QStringLiteral("expandedView"));
        QVERIFY(ev->property("ring").toStringList().contains(QStringLiteral("dz:tasks")));
        pager.choose(QStringLiteral("dz:tasks"));
        QVERIFY(QTest::qWaitFor([&] { return ev->property("shownId").toString() == u"dz:tasks"; }, 2000));
        QVERIFY(QTest::qWaitFor([&] { return find(island, QStringLiteral("todoPage")) && find(island, QStringLiteral("todoPage"))->isVisible(); }, 2000));
        QQuickItem *todo = find(island, QStringLiteral("todoPage"));
        QCOMPARE(todo->property("cardId").toString(), QStringLiteral("agenda/today")); // the page has its card
        QQuickItem *empty = find(todo, QStringLiteral("todoEmpty"));
        QVERIFY(empty && empty->isVisible()); // 今天还没有安排 + ＋ 添加待办
        QVERIFY(find(todo, QStringLiteral("todoAddFirst")));
        QMetaObject::invokeMethod(todo, "add", Q_ARG(QVariant, QStringLiteral("写周报")));
        QTRY_COMPARE(fake->answers.value(0).second, QStringLiteral("写周报"));
        QCOMPARE(fake->answers.value(0).first, QStringLiteral("agenda/today"));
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
