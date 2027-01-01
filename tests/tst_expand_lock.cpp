// Opened, the island's pages are locked (the owner saw the page list change and reload once per page after opening):
// the real IslandSurface over a real ProviderHub with a fake provider. The providers start reading as the pointer
// arrives; once open, cards arriving, leaving and re-sorting must not recreate a glyph or the page, nor change the
// order; the change shows after the island has closed.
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
Card stat(const QString &id, qint64 at, const QString &value = QStringLiteral("1")) {
    Card c = makeCard(id, 0, at);
    c.kind = QStringLiteral("stat");
    c.icon = QStringLiteral("activity");
    c.value = value;
    return c;
}

// the pager's card entries, without 岛仔's card-less pages ("dz:<key>", each default-on page is always there)
QStringList cardIds(const QStringList &order) {
    QStringList out;
    for (const auto &id : order)
        if (!id.startsWith(QLatin1String("dz:")))
            out.append(id);
    return out;
}

void collect(QQuickItem *root, const QString &name, QList<QPointer<QQuickItem>> &out) {
    if (!root)
        return;
    if (root->objectName() == name)
        out.append(root);
    for (QQuickItem *c : root->childItems())
        collect(c, name, out);
}
} // namespace

class TstExpandLock : public QObject {
    Q_OBJECT
private slots:
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral("Binding loop"))); }

    void pagesStayPutWhileOpen() {
        QTemporaryDir dir;
        ProviderHub hub;
        auto *fake = new FakeProvider(QStringLiteral("fake"));
        hub.addProvider(fake);
        fake->set({stat("fake/a", 100), stat("fake/b", 200)});
        // stat cards feed 岛仔's 系统性能 page, off by default: turned on as settings 页面管理 would
        hub.setPagesEnabled({{QStringLiteral("performance"), true}});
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

        QTest::mouseMove(&view, QPoint(240, 620));
        QTest::mouseMove(&view, QPoint(240, 2));
        // warm before open: the providers are asked for live data while the pointer rests, ahead of the lock
        QVERIFY(QTest::qWaitFor([&] { return island->property("warm").toBool(); }, 1000));
        QVERIFY(!island->property("expanded").toBool());
        QVERIFY(QTest::qWaitFor([&] { return island->property("shown").toString() == QLatin1String("expanded"); }, 3000));
        QTest::qWait(400); // the morph settles

        const QStringList order = pager.order();
        QCOMPARE(cardIds(order).size(), 2);
        QVERIFY(order.contains(QStringLiteral("dz:music"))); // every default-on page is in the ring, with or without a card
        QList<QPointer<QQuickItem>> glyphs, pages;
        collect(island, QStringLiteral("pageGlyph"), glyphs);
        collect(island, QStringLiteral("pageContent"), pages);
        QVERIFY(glyphs.size() > 1);
        QCOMPARE(pages.size(), 1);
        QPointer<QQuickItem> page = qobject_cast<QQuickItem *>(pages.first()->property("item").value<QObject *>());
        QVERIFY(page);

        // what the owner's providers do right after opening: new cards (net rate, proxy traffic), re-sorts, a value
        // changing every tick, a card leaving
        fake->set({stat("fake/a", 300, "2"), stat("fake/b", 200), stat("fake/net", 400)});
        QTest::qWait(50);
        fake->set({stat("fake/net", 500), stat("fake/a", 600, "3"), stat("fake/b", 700), stat("fake/top", 800)});
        QTest::qWait(50);
        fake->set({stat("fake/a", 900, "4"), stat("fake/net", 950), stat("fake/top", 990)});
        QTest::qWait(100);

        QCOMPARE(pager.order(), order);
        QList<QPointer<QQuickItem>> after;
        collect(island, QStringLiteral("pageGlyph"), after);
        QCOMPARE(after.size(), glyphs.size());
        for (const auto &g : std::as_const(glyphs))
            QVERIFY2(g, "a page glyph was recreated while open");
        QVERIFY2(page, "the page was reloaded while open");
        QCOMPARE(qobject_cast<QQuickItem *>(pages.first()->property("item").value<QObject *>()), page.data());

        QTest::mouseMove(&view, QPoint(240, 630));
        QVERIFY(QTest::qWaitFor([&] { return !island->property("warm").toBool(); }, 3000));
        const QStringList now = cardIds(pager.order());
        QCOMPARE(now.size(), 3); // the card that left is gone, the two that came are in, after the one that stayed
        QCOMPARE(now.first(), QStringLiteral("fake/a"));
        QVERIFY(now.contains("fake/net") && now.contains("fake/top"));
    }
};

QTEST_MAIN(TstExpandLock)
#include "tst_expand_lock.moc"
