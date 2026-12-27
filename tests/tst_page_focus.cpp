// PageFocus: the island never changes page by itself (src/ui/page_focus.h)
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "ui/page_focus.h"

using namespace island;

namespace {

constexpr int kMedia = 3; // island.js compactDefault: approval 0, voice 1, reminder 2, media 3, progress 4
constexpr int kProgress = 4;
constexpr int kReminder = 2;

QList<PageEntry> cards(std::initializer_list<PageEntry> list) { return QList<PageEntry>(list); }
const QStringList tray{QStringLiteral("tray")};

} // namespace

class TstPageFocus : public QObject {
    Q_OBJECT
private slots:
    void openPageStaysWhileTheHubReorders() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}, {"pxy/proxy", -1}, {"top/cpu", -1}}), tray, 0);
        s.setOpen(true, 0);
        s.choose("pxy/proxy", 10);
        // top and pxy bump updatedAt every sample, a backup job goes live: the hub order changes every second
        s.sync(cards({{"top/cpu", -1}, {"hako/job", kProgress}, {"pxy/proxy", -1}, {"mpris/a", kMedia}}), tray, 1000);
        s.sync(cards({{"hako/job", kProgress}, {"mpris/a", kMedia}, {"top/cpu", -1}, {"pxy/proxy", -1}}), tray, 2000);
        QCOMPARE(s.page(), "pxy/proxy");
    }

    void openingWithoutAChoiceShowsThePillAndHoldsIt() {
        PageSelection s;
        s.sync(cards({{"pxy/proxy", -1}, {"mpris/a", kMedia}}), tray, 0);
        s.setOpen(true, 0);
        QCOMPARE(s.page(), "mpris/a");
        s.sync(cards({{"rem/water", kReminder}, {"pxy/proxy", -1}, {"mpris/a", kMedia}}), tray, 500);
        QCOMPARE(s.page(), "mpris/a");
    }

    void pillKeepsItsActivityAgainstAnEqualRank() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}}), tray, 0);
        QCOMPARE(s.compact(), "mpris/a");
        // a second player starts and is now first in the hub's order
        s.sync(cards({{"mpris/b", kMedia}, {"mpris/a", kMedia}}), tray, 100);
        QCOMPARE(s.compact(), "mpris/a");
        // a strictly higher kind does take the pill in auto mode
        s.sync(cards({{"rem/water", kReminder}, {"mpris/b", kMedia}, {"mpris/a", kMedia}}), tray, 200);
        QCOMPARE(s.compact(), "rem/water");
    }

    void pillShowsTheUsersChoiceWhileItIsLive() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}, {"hako/job", kProgress}}), tray, 0);
        s.setOpen(true, 0);
        s.choose("hako/job", 10);
        s.setOpen(false, 20);
        s.sync(cards({{"rem/water", kReminder}, {"mpris/a", kMedia}, {"hako/job", kProgress}}), tray, 100);
        QCOMPARE(s.compact(), "hako/job");
        // the job ends: the pill goes back to ranking, the choice still opens the page
        s.sync(cards({{"rem/water", kReminder}, {"mpris/a", kMedia}, {"hako/job", -1}}), tray, 200);
        QCOMPARE(s.compact(), "rem/water");
        s.setOpen(true, 300);
        QCOMPARE(s.page(), "hako/job");
    }

    void choiceSurvivesCollapseAndReopen() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}, {"pxy/proxy", -1}}), tray, 0);
        s.setOpen(true, 0);
        s.choose("tray", 1);
        s.setOpen(false, 2);
        s.sync(cards({{"pxy/proxy", -1}, {"mpris/a", kMedia}}), tray, 3);
        s.setOpen(true, 4);
        QCOMPARE(s.page(), "tray");
    }

    void missingCardIsCoveredThenRestoredWithinGrace() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}, {"pxy/proxy", -1}}), tray, 0);
        s.setOpen(true, 0);
        s.choose("mpris/a", 0);
        // the player reports Stopped between two songs
        s.sync(cards({{"pxy/proxy", -1}}), tray, 1000);
        QCOMPARE(s.page(), "pxy/proxy");
        s.sync(cards({{"mpris/a", kMedia}, {"pxy/proxy", -1}}), tray, 2500);
        QCOMPARE(s.page(), "mpris/a");
    }

    void missingCardPastGraceIsNoLongerTheChoice() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}, {"pxy/proxy", -1}}), tray, 0);
        s.setOpen(true, 0);
        s.choose("mpris/a", 0);
        s.sync(cards({{"pxy/proxy", -1}}), tray, 1000);
        s.sync(cards({{"pxy/proxy", -1}}), tray, 1000 + PageSelection::kGraceMs + 1);
        s.sync(cards({{"mpris/a", kMedia}, {"pxy/proxy", -1}}), tray, 9000);
        QCOMPARE(s.page(), "pxy/proxy");
        QCOMPARE(s.mode(), PageSelection::Mode::Auto);
    }

    void pinnedPageOpensFirstAndHoldsThePill() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}, {"pxy/proxy", -1}}), tray, 0);
        s.setPinned("pxy/proxy", 0);
        QCOMPARE(s.compact(), "pxy/proxy"); // pinned: in the pill even though it is not a live activity
        s.setOpen(true, 1);
        QCOMPARE(s.page(), "pxy/proxy");
        s.choose("mpris/a", 2); // browsing away while open is allowed
        QCOMPARE(s.page(), "mpris/a");
        s.setOpen(false, 3);
        s.setOpen(true, 4);
        QCOMPARE(s.page(), "pxy/proxy");
    }

    void pinnedTrayOpensTheDrawerAndLeavesThePillToRanking() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}}), tray, 0);
        s.setPinned("tray", 0);
        QCOMPARE(s.compact(), "mpris/a");
        s.setOpen(true, 1);
        QCOMPARE(s.page(), "tray");
    }

    void orderIsArrivalOrderWithTheDrawerLast() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}, {"pxy/proxy", -1}}), tray, 0);
        s.sync(cards({{"hako/job", kProgress}, {"pxy/proxy", -1}, {"mpris/a", kMedia}}), tray, 1);
        QCOMPARE(s.order(), QStringList({"mpris/a", "pxy/proxy", "hako/job", "tray"}));
        s.sync(cards({{"hako/job", kProgress}, {"mpris/a", kMedia}}), tray, 2);
        QCOMPARE(s.order(), QStringList({"mpris/a", "hako/job", "tray"}));
    }

    // opened: the pages are a snapshot. Cards that arrive (the net rate, a backup job) wait for the next opening, a
    // card that leaves keeps its spot, the hub's re-sorting moves nothing; after closing the order catches up
    void pagesAreLockedWhileOpen() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}, {"pxy/proxy", -1}}), tray, 0);
        s.setOpen(true, 0);
        const QStringList atOpen = s.order();
        s.sync(cards({{"net/rate", -1}, {"pxy/proxy", -1}, {"mpris/a", kMedia}}), tray, 100);
        s.sync(cards({{"top/cpu", -1}, {"net/rate", -1}, {"hako/job", kProgress}, {"mpris/a", kMedia}, {"pxy/proxy", -1}}),
               tray, 200);
        QCOMPARE(s.order(), atOpen);
        s.sync(cards({{"net/rate", -1}, {"mpris/a", kMedia}}), tray, 300); // the proxy card went away
        QCOMPARE(s.order(), atOpen);
        QCOMPARE(s.page(), "mpris/a");
        s.choose("net/rate", 400); // not a page yet: ignored
        QCOMPARE(s.page(), "mpris/a");
        s.setOpen(false, 500);
        QCOMPARE(s.order(), QStringList({"mpris/a", "net/rate", "tray"}));
    }

    void leavingCardOfTheOpenPageIsCoveredWithoutReordering() {
        PageSelection s;
        s.sync(cards({{"mpris/a", kMedia}, {"pxy/proxy", -1}}), tray, 0);
        s.setOpen(true, 0);
        s.choose("pxy/proxy", 0);
        s.sync(cards({{"mpris/a", kMedia}}), tray, 100);
        QCOMPARE(s.page(), "mpris/a");
        QCOMPARE(s.order(), QStringList({"mpris/a", "pxy/proxy", "tray"}));
    }

    void pinIsKeptAcrossRestarts() {
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("hx-island.conf"));
        {
            PageFocus f(file);
            f.sync({QVariantMap{{"id", "pxy/proxy"}, {"rank", -1}}}, tray);
            QSignalSpy spy(&f, &PageFocus::pinnedChanged);
            f.pin(QStringLiteral("pxy/proxy"));
            QCOMPARE(spy.count(), 1);
        }
        {
            PageFocus f(file);
            QCOMPARE(f.pinned(), "pxy/proxy");
            f.unpin();
        }
        PageFocus f(file);
        QCOMPARE(f.pinned(), QString());
    }

    void noChangeSignalWhenNothingMoved() {
        QTemporaryDir dir;
        PageFocus f(dir.filePath(QStringLiteral("hx-island.conf")));
        const QVariantList list{QVariantMap{{"id", "mpris/a"}, {"rank", kMedia}}};
        f.sync(list, tray);
        QSignalSpy page(&f, &PageFocus::pageChanged), compact(&f, &PageFocus::compactChanged),
            order(&f, &PageFocus::orderChanged), pinned(&f, &PageFocus::pinnedChanged);
        f.sync(list, tray);
        QCOMPARE(page.count() + compact.count() + order.count() + pinned.count(), 0);
    }

    // the pill's card is announced from the event loop, once, never from inside the call that moved it:
    // IslandSurface's `shown` reads it and calls setOpen when it changes (it was a binding loop)
    void compactIsAnnouncedLater() {
        QTemporaryDir dir;
        PageFocus f(dir.filePath(QStringLiteral("hx-island.conf")));
        QSignalSpy page(&f, &PageFocus::pageChanged), compact(&f, &PageFocus::compactChanged);
        f.sync({QVariantMap{{"id", "mpris/a"}, {"rank", kMedia}}}, tray);
        f.sync({QVariantMap{{"id", "mpris/a"}, {"rank", kMedia}}, QVariantMap{{"id", "hako/job"}, {"rank", 0}}}, tray);
        QCOMPARE(f.compact(), QStringLiteral("hako/job"));
        QCOMPARE(compact.count(), 0);
        QCOMPARE(page.count(), 2);
        QTRY_COMPARE(compact.count(), 1);
        f.setOpen(true);
        QCOMPARE(f.page(), QStringLiteral("hako/job"));
    }
};

QTEST_GUILESS_MAIN(TstPageFocus)
#include "tst_page_focus.moc"
