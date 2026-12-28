// The expanded island's glyph row and its page stay in sync (the owner saw the 6th glyph underlined, a network glyph,
// over the Tokei page whose clock was the 1st glyph): the real IslandSurface over a real ProviderHub. While the hub
// re-sorts, adds and drops cards, every glyph draws its own card's icon, the underlined glyph is the page shown, and
// the page's header draws that same icon; tapping each glyph shows that glyph's card. No two cards share a glyph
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

    QHash<QString, QString> iconOf;

    // every glyph shows its own card, exactly one is current and it is the page shown, the header shows its icon
    QString check(QQuickItem *island) {
        QQuickItem *view = find(island, QStringLiteral("expandedView"));
        if (!view)
            return QStringLiteral("no expanded view");
        const QString shown = view->property("shownId").toString();
        QList<QQuickItem *> glyphs;
        collect(view, QStringLiteral("pageGlyph"), glyphs);
        int current = 0;
        QSet<QString> drawn;
        for (QQuickItem *g : glyphs) {
            const QString id = g->property("modelData").toString();
            const QString icon = find(g, QStringLiteral("glyphIcon"))->property("chosen").toString();
            if (icon != iconOf.value(id))
                return QStringLiteral("glyph %1 draws %2, its card is %3").arg(id, icon, iconOf.value(id));
            if (drawn.contains(icon))
                return QStringLiteral("two glyphs draw %1").arg(icon);
            drawn.insert(icon);
            if (g->property("current").toBool()) {
                ++current;
                if (id != shown)
                    return QStringLiteral("glyph %1 is underlined, page %2 is shown").arg(id, shown);
            }
        }
        if (current != 1)
            return QStringLiteral("%1 glyphs underlined").arg(current);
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
        QQuickItem *header = find(view, QStringLiteral("pageHeaderIcon"));
        if (header && header->property("icon").toString().section('|', 0, 0) != iconOf.value(shown))
            return QStringLiteral("page %1 header draws %2").arg(shown, header->property("icon").toString());
        return {};
    }

private slots:
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral("Binding loop"))); }

    void glyphsPagesAndIconsStayInSync() {
        QTemporaryDir dir;
        ProviderHub hub;
        auto *fake = new FakeProvider(QStringLiteral("fake"));
        hub.addProvider(fake);
        iconOf = {{QStringLiteral("fake/tokei"), QStringLiteral("clock")}, {QStringLiteral("fake/webx"), QStringLiteral("server")},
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
        view.resize(480, 640);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        QVERIFY(island);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));

        for (int round = 0; round < 3; ++round) {
            QTest::mouseMove(&view, QPoint(240, 620));
            QTest::mouseMove(&view, QPoint(240, 2));
            QVERIFY(QTest::qWaitFor([&] { return island->property("shown").toString() == QLatin1String("expanded"); }, 3000));
            QTest::qWait(300);
            QCOMPARE(check(island), QString());

            // the hub re-sorts every tick (updatedAt), as the owner's net / top / tokei cards do
            for (int tick = 0; tick < 6; ++tick) {
                QStringList o = ids;
                std::rotate(o.begin(), o.begin() + (tick * 2 + round) % o.size(), o.end());
                fake->set(all(2000 + 100 * tick + 1000 * round, o));
                QTest::qWait(30);
                QCOMPARE(check(island), QString());
            }
            // tap every glyph: its card is the page
            QQuickItem *ev = find(island, QStringLiteral("expandedView"));
            for (const QString &id : pager.order()) {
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
            // a card leaving and coming back between openings, re-sorted
            fake->set(all(20000 + round, {"fake/net", "fake/top", "fake/tokei", "fake/webx", "fake/hako", "fake/speed"}));
            QTest::qWait(50);
        }
    }

    // the redundant page dots are gone: the glyph row already says where the page is
    void noPageDots() {
        ProviderHub hub;
        auto *fake = new FakeProvider(QStringLiteral("fake"));
        hub.addProvider(fake);
        fake->set({stat("fake/a", "clock", 1), stat("fake/b", "server", 2)});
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
        QList<QQuickItem *> dots;
        collect(island, QStringLiteral("pageDot"), dots);
        QCOMPARE(dots.size(), 0);
    }
};

QTEST_MAIN(TstTabSync)
#include "tst_tab_sync.moc"
