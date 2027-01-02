// PageRegistry: a page the island shows is on (页面管理) AND has content; the open page falls back to the nearest
// page that is still there (src/ui/page_registry.h, src/ui/page_focus.h)
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QtTest>

#include "ui/page_focus.h"
#include "ui/page_registry.h"

using namespace island;

namespace {

QVariantMap card(const QString &id, const QString &provider, const QString &kind, QVariantMap extra = {}) {
    extra.insert(QStringLiteral("id"), id);
    extra.insert(QStringLiteral("provider"), provider);
    extra.insert(QStringLiteral("kind"), kind);
    return extra;
}

QVariantMap song() { return card("mpris/a", "mpris", "media", {{"value", "1:00"}}); }
QVariantMap weatherUnset() {
    return card("weather/now", "weather", "weather", {{"detail", QVariantMap{{"unset", true}}}});
}
QVariantMap weatherNow() {
    return card("weather/now", "weather", "weather", {{"value", "21°"}, {"detail", QVariantMap{{"pill", true}}}});
}
QVariantMap quota(int accounts) {
    QVariantList items;
    for (int i = 0; i < accounts; ++i)
        items << QVariantMap{{"name", "Codex"}};
    return card("aiquota/all", "aiquota", "quota", {{"items", items}});
}
QVariantMap agenda(bool todo, bool event, bool water) {
    QVariantList items;
    if (todo)
        items << QVariantMap{{"kind", "todo"}, {"title", "写周报"}};
    if (event)
        items << QVariantMap{{"kind", "event"}, {"title", "站会"}};
    return card("agenda/today", "agenda", "agenda",
                {{"detail", QVariantMap{{"items", items}, {"water", QVariantMap{{"enabled", water}}}}}});
}

} // namespace

class TstPageRegistry : public QObject {
    Q_OBJECT
private slots:
    void nothingHasContentWithNoCards() { QVERIFY(contentPages({}).isEmpty()); }

    // #174 (UX audit P0): every page that is on shows with or without content; only pages turned off stay out
    void everyPageThatIsOnShowsEvenEmpty() {
        QCOMPARE(visiblePages({}, {}, {}), (QStringList{"hx-apps", "music", "focus", "health", "tasks", "mail", "quota", "calendar", "weather", "time-island", "wireless"})); // 置物架 and 系统性能 are off by default
        // the owner's page set (~/.config/hx-island/config.json): calendar / focus / quota / tasks off
        const QVariantMap owner{{"calendar", false}, {"focus", false}, {"quota", false}, {"tasks", false}};
        QCOMPARE(visiblePages({}, owner, {}),
                 QStringList({"hx-apps", "music", "health", "mail", "weather", "time-island", "wireless"}));
        QCOMPARE(visiblePages({song()}, owner, {}), visiblePages({}, owner, {}));
        QVERIFY(visiblePages({}, {{"shelf", true}}, {}).contains("shelf"));
    }


    void emptyCardsDoNotCount() {
        // a weather card asking for a city, a quota card with no account, a shelf with no file, no devices
        const QVariantList cards{weatherUnset(), quota(0), card("shelf/files", "shelf", "shelf"),
                                 card("bt/devices", "bluetooth", "wireless", {{"detail", QVariantMap{{"devices", QVariantList{}}}}})};
        QVERIFY(contentPages(cards).isEmpty());
        QCOMPARE(visiblePages(cards, {}, {}), visiblePages({}, {}, {})); // still shown: their empty states
    }

    void cardsWithDataCount() {
        const QVariantList cards{song(), weatherNow(), quota(1),
                                 card("bt/devices", "bluetooth", "wireless",
                                      {{"detail", QVariantMap{{"devices", QVariantList{QVariantMap{{"name", "耳机"}}}}}}}),
                                 card("notify/inbox", "notify", "notify")};
        QVERIFY(contentPages(cards) == (QSet<QString>{"music", "mail", "quota", "weather", "wireless"}));
    }

    void agendaFeedsFocusAndWhatItHas() {
        QVERIFY(contentPages({agenda(false, false, false)}) == QSet<QString>({"focus"}));
        QVERIFY(contentPages({agenda(true, true, true)}) == (QSet<QString>{"focus", "health", "tasks", "calendar"}));
    }

    void offPagesStayHiddenEvenWithData() {
        const QVariantList cards{song(), weatherNow()};
        QVERIFY(!visiblePages(cards, {{"music", false}}, {}).contains("music"));
        QVERIFY(visiblePages(cards, {{"music", false}}, {}).contains("weather"));
        // 系统性能 is off by default (daozai model.rs:575) until turned on
        const QVariantList stat{card("net/rate", "net", "stat", {{"detail", QVariantMap{{"down", 1}}}})};
        QVERIFY(!visiblePages(stat, {}, {}).contains("performance"));
        QVERIFY(visiblePages(stat, {{"performance", true}}, {}).contains("performance"));
    }

    void followsThePageOrder() {
        const QVariantList cards{song(), weatherNow()};
        QCOMPARE(visiblePages(cards, {}, {"weather"}).mid(0, 3), QStringList({"weather", "hx-apps", "music"}));
    }

    void osdAndPagelessCardsGiveNoPage() {
        QCOMPARE(pageOfCard(card("osd/vol", "osd", "osd")), QString());
        QCOMPARE(pageOfCard(card("voice/mic", "voice", "voice")), QString());
        QCOMPARE(pageOfCard(card("pxy/proxy", "pxy", "toggle")), "hx-apps"); // HX 应用 (tst_hx_apps)
        QCOMPARE(pageOfCard(card("bt/d", "bluetooth", "wireless")), "wireless");
        QCOMPARE(pageOfCard(song()), "music");
    }

    void nearestVisibleFallsBack() {
        const QStringList visible{"music", "quota", "wireless"};
        QCOMPARE(nearestVisible("quota", visible, {}), "quota");
        QCOMPARE(nearestVisible("mail", visible, {}), "quota");      // mail(5) -> quota(6)
        QCOMPARE(nearestVisible("focus", visible, {}), "music");     // focus(1) -> music(0)
        QCOMPARE(nearestVisible("weather", visible, {}), "quota");   // weather(8): quota(6) and wireless(11), quota nearer
        QCOMPARE(nearestVisible("shelf", {"focus", "mail"}, {}), "mail"); // shelf(3): focus(1) and mail(5) tie, forward wins
        QCOMPARE(nearestVisible("music", {}, {}), QString());
    }

    void liveFromTheHubModel() {
        QStandardItemModel model;
        model.setItemRoleNames({{Qt::UserRole + 1, "id"}, {Qt::UserRole + 2, "kind"}, {Qt::UserRole + 3, "provider"},
                                {Qt::UserRole + 4, "value"}, {Qt::UserRole + 5, "detail"}, {Qt::UserRole + 6, "items"}});
        PageRegistry reg;
        reg.setHub(&model);
        const QStringList on = visiblePages({}, {}, {});
        QCOMPARE(reg.visiblePages(), on);
        QSignalSpy spy(&reg, &PageRegistry::contentChanged);
        auto *row = new QStandardItem;
        row->setData("mpris/a", Qt::UserRole + 1);
        row->setData("media", Qt::UserRole + 2);
        row->setData("mpris", Qt::UserRole + 3);
        model.appendRow(row);
        QCOMPARE(reg.visiblePages(), on); // content never moves a page in or out
        QCOMPARE(reg.contentPageList(), QStringList({"music"}));
        QCOMPARE(spy.count(), 1);
        QVERIFY(reg.hasContent("music"));
        QVERIFY(!reg.hasContent("weather"));
        model.removeRow(0);
        QCOMPARE(reg.visiblePages(), on);
        QVERIFY(!reg.hasContent("music"));
        QCOMPARE(spy.count(), 2);
    }

    void bannerHasNoPage() {
        const QVariantMap banner{{"id", "notify/banner"}, {"kind", "banner"}, {"provider", "notify"}, {"value", "1"}};
        QCOMPARE(pageOfCard(banner), QString());
        QVERIFY(contentPages({banner}).isEmpty());
    }

    // rows changing in place (#117): roles the pages do not read are ignored, a burst is one re-read
    void dataChangedIsFilteredAndCoalesced() {
        QStandardItemModel model;
        model.setItemRoleNames({{Qt::UserRole + 1, "id"}, {Qt::UserRole + 2, "kind"}, {Qt::UserRole + 3, "provider"},
                                {Qt::UserRole + 4, "value"}, {Qt::UserRole + 5, "detail"}, {Qt::UserRole + 6, "items"},
                                {Qt::UserRole + 7, "level"}});
        auto *row = new QStandardItem;
        row->setData("mpris/a", Qt::UserRole + 1);
        row->setData("media", Qt::UserRole + 2);
        row->setData("mpris", Qt::UserRole + 3);
        model.appendRow(row);
        PageRegistry reg;
        reg.setHub(&model);
        QCOMPARE(reg.contentPageList(), QStringList({"music"}));
        const int reads = reg.modelReads();
        for (int i = 0; i < 20; ++i)
            row->setData(i / 20.0, Qt::UserRole + 7); // the level role: nothing the pages read
        QCoreApplication::processEvents();
        QCOMPARE(reg.modelReads(), reads);
        for (int i = 0; i < 20; ++i)
            row->setData(QString::number(i), Qt::UserRole + 4);
        QCOMPARE(reg.modelReads(), reads); // not yet: coalesced
        QTRY_COMPARE(reg.modelReads(), reads + 1);
        QCOMPARE(reg.contentPageList(), QStringList({"music"}));
    }

    void settingsRowsSayWhichPagesHaveData() {
        PageRegistry reg;
        reg.setCards({song()});
        const QVariantList pages = reg.pages();
        QCOMPARE(pages.size(), daozaiPages().size());
        for (const QVariant &v : pages) {
            const QVariantMap p = v.toMap();
            QCOMPARE(p.value("hasContent").toBool(), p.value("key").toString() == u"music");
            QCOMPARE(p.value("visible").toBool(), p.value("enabled").toBool()); // on = shown, content or not
        }
    }

    void openPageThatLosesItsContentGoesToTheNearestPage() {
        PageSelection s;
        // slots in page order: music 0, mail 5, quota 6, weather 8
        const QList<PageEntry> all{{"mpris/a", -1, 0}, {"notify/inbox", -1, 5}, {"aiquota/all", -1, 6}, {"weather/now", -1, 8}};
        s.sync(all, {"tray"}, 0);
        s.setOpen(true, 0);
        s.choose("notify/inbox", 0);
        QCOMPARE(s.page(), "notify/inbox");
        // the inbox is read empty: 邮箱 has nothing to show and leaves the pager
        s.sync({{"mpris/a", -1, 0}, {"aiquota/all", -1, 6}, {"weather/now", -1, 8}}, {"tray"}, 100);
        QCOMPARE(s.page(), "aiquota/all");
    }
};

QTEST_GUILESS_MAIN(TstPageRegistry)
#include "tst_page_registry.moc"
