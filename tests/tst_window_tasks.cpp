// The left rail's 运行中的程序 source (core/window_tasks.h): which of KWin's windows are rows (mapped, on the task bar,
// not the island itself), their order and the foreground mark, the fixture, and activation
#include <QSignalSpy>
#include <QtTest>

#include "core/window_tasks.h"

using namespace island;

namespace {
WindowState win(const QString &id, quint32 flags, quint64 seq, qint64 pid = 100) {
    WindowState w;
    w.id = id;
    w.title = id + QStringLiteral(" title");
    w.appId = QStringLiteral("org.example.") + id;
    w.flags = flags;
    w.seq = seq;
    w.pid = pid;
    return w;
}
QStringList ids(const QVariantList &rows) {
    QStringList out;
    for (const QVariant &r : rows)
        out << r.toMap().value(QStringLiteral("id")).toString();
    return out;
}
} // namespace

class TstWindowTasks : public QObject {
    Q_OBJECT
private slots:
    void rowsFilterAndOrder() {
        WindowState unmapped = win(QStringLiteral("gone"), 0, 5);
        unmapped.mapped = false;
        const QList<WindowState> states{win(QStringLiteral("b"), winstate::kActive, 2), win(QStringLiteral("a"), 0, 1),
                                        win(QStringLiteral("panel"), winstate::kSkipTaskbar, 3),
                                        win(QStringLiteral("osd"), winstate::kSkipSwitcher, 4), unmapped,
                                        win(QStringLiteral("self"), 0, 6, 42), win(QStringLiteral("c"), winstate::kMinimized, 7)};
        const QVariantList rows = windowRows(states, 42);
        QCOMPARE(ids(rows), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}));
        QCOMPARE(rows[1].toMap().value(QStringLiteral("active")).toBool(), true);
        QCOMPARE(rows[0].toMap().value(QStringLiteral("active")).toBool(), false);
        QCOMPARE(rows[2].toMap().value(QStringLiteral("minimized")).toBool(), true);
    }

    void iconFallbacks() {
        WindowState themed = win(QStringLiteral("t"), 0, 1);
        themed.themedIcon = QStringLiteral("firefox");
        WindowState bare = win(QStringLiteral("b"), 0, 2);
        WindowState looked = win(QStringLiteral("l"), 0, 3);
        const QVariantList rows = windowRows({themed, bare, looked}, 0, [](const WindowState &w) {
            return w.id == QLatin1String("l") ? QStringLiteral("/usr/share/icons/l.png") : QString();
        });
        QCOMPARE(rows[0].toMap().value(QStringLiteral("icon")).toString(), QStringLiteral("firefox"));
        QCOMPARE(rows[1].toMap().value(QStringLiteral("icon")).toString(), QStringLiteral("org.example.b")); // the app id
        QCOMPARE(rows[2].toMap().value(QStringLiteral("icon")).toString(), QStringLiteral("/usr/share/icons/l.png"));
    }

    void liveUpdates() {
        WindowTasks t;
        QSignalSpy spy(&t, &WindowTasks::windowsChanged);
        QStringList asked;
        t.activator = [&](const QString &id) { asked << id; };
        t.upsert(win(QStringLiteral("a"), winstate::kActive, 0, 0));
        t.upsert(win(QStringLiteral("b"), 0, 0, 0));
        QCOMPARE(ids(t.windows()), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
        t.upsert(win(QStringLiteral("a"), 0, 0, 0)); // a changes: keeps its place
        t.upsert(win(QStringLiteral("b"), winstate::kActive, 0, 0));
        QCOMPARE(ids(t.windows()), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
        QCOMPARE(t.windows()[1].toMap().value(QStringLiteral("active")).toBool(), true);
        const int n = spy.count();
        t.upsert(win(QStringLiteral("b"), winstate::kActive, 0, 0)); // nothing new: no change signal
        QCOMPARE(spy.count(), n);
        t.remove(QStringLiteral("a"));
        QCOMPARE(ids(t.windows()), QStringList{QStringLiteral("b")});
        t.activate(QStringLiteral("b"));
        QCOMPARE(asked, QStringList{QStringLiteral("b")});
    }

    void fixture() {
        qputenv("HX_ISLAND_FAKE_WINDOWS", "1");
        std::unique_ptr<WindowTasks> t(WindowTasks::create(QString(), nullptr));
        qunsetenv("HX_ISLAND_FAKE_WINDOWS");
        QVERIFY(t->fake());
        QVERIFY(t->available());
        const QStringList got = ids(t->windows());
        QCOMPARE(got.size(), 5); // KRunner skips the task bar
        QVERIFY(!got.contains(QStringLiteral("w-krunner")));
        auto activeId = [&] {
            for (const QVariant &r : t->windows())
                if (r.toMap().value(QStringLiteral("active")).toBool())
                    return r.toMap().value(QStringLiteral("id")).toString();
            return QString();
        };
        QCOMPARE(activeId(), QStringLiteral("w-konsole"));
        t->activate(QStringLiteral("w-code")); // the fixture brings the clicked one to the front
        QCOMPARE(activeId(), QStringLiteral("w-code"));
    }

    void noSourceIsUnavailable() {
        WindowTasks t;
        QVERIFY(!t.available());
        QVERIFY(t.windows().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstWindowTasks)
#include "tst_window_tasks.moc"
