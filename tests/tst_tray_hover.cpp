// Hovering a tray icon in the island's drawer names it (the owner saw nothing): the real IslandSurface with a
// TrayModel, opened on the tray page by the pointer as on the desktop; the pointer over an icon lights it, the line
// under the grid names it and the Tooltip shows its name as plain text
#include <functional>

#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QtTest>

#include "core/provider_hub.h"
#include "core/tray_model.h"
#include "fake_provider.h"
#include "ui/page_focus.h"

using namespace island;

namespace {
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
TrayItem item(const QString &key, const QString &id, const QString &title, const QString &tip) {
    TrayItem t;
    t.key = key;
    t.id = id;
    t.title = title;
    t.tooltipTitle = tip.section(QLatin1Char('\n'), 0, 0);
    t.tooltipText = tip.section(QLatin1Char('\n'), 1);
    t.look = QStringLiteral("glyph:circle");
    return t;
}
// the visible ToolTip: Repeater delegates have no QObject parent, so walk the item tree
QObject *visibleTooltip(QQuickView &view) {
    QObject *out = nullptr;
    std::function<void(QQuickItem *)> walk = [&](QQuickItem *it) {
        for (QObject *o : it->children())
            if (o->inherits("QQuickToolTip") && o->property("visible").toBool())
                out = o;
        for (QQuickItem *c : it->childItems())
            walk(c);
    };
    walk(view.contentItem());
    return out;
}
QString shownTooltip(QQuickView &view) {
    QObject *tip = visibleTooltip(view);
    return tip ? tip->property("text").toString() : QString();
}
// the shown ToolTip's box in the window: it must lie inside the surface, or the compositor cuts it off
QRectF tooltipBox(QQuickView &view) {
    QObject *tip = visibleTooltip(view);
    auto *bg = tip ? tip->property("background").value<QQuickItem *>() : nullptr;
    return bg ? bg->mapRectToScene(QRectF(0, 0, bg->width(), bg->height())) : QRectF();
}
} // namespace

class TstTrayHover : public QObject {
    Q_OBJECT
private slots:
    void hoverNamesTheItem() {
        QTemporaryDir dir;
        ProviderHub hub;
        hub.addProvider(new FakeProvider(QStringLiteral("fake")));
        PageFocus pager(dir.filePath(QStringLiteral("pager.conf")));
        TrayModel tray;
        tray.setHosting(true);
        tray.upsert(item(QStringLiteral("t1"), QStringLiteral("chrome_status_icon_1"), QString(), QString()));
        TrayItem qq = item(QStringLiteral("t2"), QStringLiteral("qq-id"), QString(), QString());
        qq.appName = QStringLiteral("QQ");
        tray.upsert(qq);
        tray.upsert(item(QStringLiteral("t3"), QStringLiteral("hx-pxy-client"), QStringLiteral("hx-pxy-client"),
                         QStringLiteral("HX-Pxy · 规则模式\n↑ 124 KB/s")));
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        view.setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(&hub)},
                                   {QStringLiteral("pager"), QVariant::fromValue<QObject *>(&pager)},
                                   {QStringLiteral("tray"), QVariant::fromValue<QObject *>(&tray)},
                                   {QStringLiteral("settings"), QVariantMap{{QStringLiteral("hoverHoldMs"), 300}}}});
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(480, 640);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        QVERIFY(island);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));

        QTest::mouseMove(&view, QPoint(240, 2));
        QVERIFY(QTest::qWaitFor([&] { return island->property("shown").toString() == QLatin1String("expanded"); }, 3000));
        QQuickItem *ev = nullptr;
        QVERIFY(QTest::qWaitFor([&] { return (ev = find(island, QStringLiteral("expandedView"))) != nullptr; }, 2000));
        QMetaObject::invokeMethod(ev, "pageRequested", Q_ARG(QString, QStringLiteral("tray")));
        QList<QQuickItem *> icons;
        QVERIFY2(QTest::qWaitFor([&] { icons.clear(); collect(island, QStringLiteral("trayIcon"), icons); return icons.size() == 3; }, 2000),
                 qPrintable(QStringLiteral("%1 tray icons, page %2 (%3) of %4").arg(icons.size())
                                .arg(ev->property("shownId").toString(), ev->property("kind").toString(),
                                     ev->property("ring").toStringList().join(u' '))));
        QTest::qWait(400); // the shape settles

        const QStringList want = {QStringLiteral("chrome_status_icon_1"), QStringLiteral("QQ"), QStringLiteral("HX-Pxy · 规则模式")};
        for (int i = 0; i < icons.size(); ++i) {
            QQuickItem *icon = icons.at(i);
            const QPointF c = icon->mapToScene(QPointF(icon->width() / 2, icon->height() / 2));
            QTest::mouseMove(&view, c.toPoint() + QPoint(1, 0));
            QTest::mouseMove(&view, c.toPoint());
            QVERIFY2(QTest::qWaitFor([&] { return icon->property("hovered").toBool(); }, 1000),
                     qPrintable(QStringLiteral("icon %1 at %2,%3 not hovered").arg(i).arg(c.x()).arg(c.y())));
            QQuickItem *line = find(island, QStringLiteral("trayHoverLine"));
            QVERIFY(line);
            QTRY_COMPARE_WITH_TIMEOUT(line->property("text").toString(), want.at(i), 1000);
            QTRY_VERIFY_WITH_TIMEOUT(shownTooltip(view).startsWith(want.at(i)), 1500);
            const QRectF box = tooltipBox(view);
            QVERIFY2(!box.isEmpty() && QRectF(0, 0, view.width(), view.height()).contains(box),
                     qPrintable(QStringLiteral("tooltip %1 at %2,%3 %4x%5 leaves the surface").arg(i)
                                    .arg(box.x()).arg(box.y()).arg(box.width()).arg(box.height())));
        }
        QTRY_VERIFY(shownTooltip(view).contains(QStringLiteral("↑ 124 KB/s")));
        QCOMPARE(island->property("shown").toString(), QStringLiteral("expanded"));
    }
};

QTEST_MAIN(TstTrayHover)
#include "tst_tray_hover.moc"
