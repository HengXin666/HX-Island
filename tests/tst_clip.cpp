// clip: Klipper's history as the page lists it, pins kept by the island, password copies never listed
#include <QDBusMessage>
#include <QJsonDocument>
#include <QMimeData>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "providers/clip_provider.h"

using namespace island;

namespace {

QDBusConnection noBus() { return QDBusConnection(QStringLiteral("island-test-no-bus")); }

QStringList texts(const QVariantList &items) {
    QStringList out;
    for (const QVariant &v : items)
        out.append(v.toMap().value("text").toString());
    return out;
}

} // namespace

class TstClip : public QObject {
    Q_OBJECT
private slots:
    void historyKeepsTheNewestTexts() {
        QStringList menu{"hello", "  ", "▨ 640x480 32bpp", "hello", "world"};
        for (int i = 0; i < 40; ++i)
            menu.append(QStringLiteral("t%1").arg(i));
        const auto list = parseKlipperHistory(menu, 30);
        QCOMPARE(list.size(), 30);
        QCOMPARE(list.at(0).text, QStringLiteral("hello"));
        QCOMPARE(list.at(1).text, QStringLiteral("world"));
        QCOMPARE(list.last().text, QStringLiteral("t27"));
        QCOMPARE(list.at(0).key, clipKey("hello"));
    }

    void secretCopiesAreSkipped() {
        const auto list = parseKlipperHistory({"hunter2", "note"}, 30, {clipKey("hunter2")});
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.first().text, QStringLiteral("note"));
        QMimeData secret;
        secret.setText("hunter2");
        secret.setData("x-kde-passwordManagerHint", "secret");
        QVERIFY(isSecretCopy(&secret));
        QMimeData plain;
        plain.setText("note");
        QVERIFY(!isSecretCopy(&plain));
        QVERIFY(!isSecretCopy(nullptr));
    }

    void previewIsOneLine() {
        QCOMPARE(clipPreview("a\n\n  b\tc"), QStringLiteral("a b c"));
        QCOMPARE(clipPreview(QString(300, 'x'), 10), QString(9, 'x') + QStringLiteral("…"));
    }

    void excerptKeepsLineBreaks() {
        QCOMPARE(clipExcerpt("\n\n  a  \nb\n\n"), QStringLiteral("  a\nb"));
        QCOMPARE(clipExcerpt("1\n2\n3\n4", 600, 2), QStringLiteral("1\n2…"));
        QCOMPARE(clipExcerpt(QString(700, 'x')), QString(600, 'x') + QStringLiteral("…"));
    }

    void rowsCarryPreviewAndFirstSeen() {
        QTemporaryDir d;
        ClipProvider p(d.filePath("pins.json"), 30, noBus());
        p.applyHistory({"one\ntwo\nthree"});
        const QVariantMap first = p.cards().first().items.first().toMap();
        QCOMPARE(first.value("text").toString(), QStringLiteral("one two three"));
        QCOMPARE(first.value("full").toString(), QStringLiteral("one\ntwo\nthree"));
        QCOMPARE(first.value("lines").toInt(), 3);
        const qint64 at = first.value("at").toLongLong();
        QVERIFY(at > 0);
        p.applyHistory({"new", "one\ntwo\nthree"}); // a text keeps the time it was first seen
        const auto items = p.cards().first().items;
        QCOMPARE(items.at(1).toMap().value("at").toLongLong(), at);
    }

    void pinsRoundTrip() {
        const QStringList pins{"多行\n文本", "b"};
        QCOMPARE(parsePins(serializePins(pins)), pins);
        QCOMPARE(parsePins(QJsonDocument::fromJson(R"({"pins":["a","a"," ",3]})").object()), QStringList({"a"}));
        QVERIFY(parsePins({}).isEmpty());
    }

    void copyAsksKlipper() {
        const QDBusMessage m = klipperSetMessage("abc");
        QCOMPARE(m.service(), QStringLiteral("org.kde.klipper"));
        QCOMPARE(m.path(), QStringLiteral("/klipper"));
        QCOMPARE(m.interface(), QStringLiteral("org.kde.klipper.klipper"));
        QCOMPARE(m.member(), QStringLiteral("setClipboardContents"));
        QCOMPARE(m.arguments().at(0).toString(), QStringLiteral("abc"));
        QCOMPARE(klipperHistoryMessage().member(), QStringLiteral("getClipboardHistoryMenu"));
    }

    void noKlipperNoCard() {
        QTemporaryDir d;
        ClipProvider p(d.filePath("pins.json"), 30, noBus());
        QVERIFY(p.cards().isEmpty());
    }

    void pinsComeFirstAndSurviveARestart() {
        QTemporaryDir d;
        const QString file = d.filePath("data/pins.json");
        {
            ClipProvider p(file, 30, noBus());
            p.applyHistory({"new", "old", "older"});
            QCOMPARE(texts(p.cards().first().items), QStringList({"new", "old", "older"}));
            QSignalSpy changed(&p, &Provider::cardsChanged);
            p.activate("clip/history", "pin:" + clipKey("old"));
            QCOMPARE(changed.count(), 1);
            const auto items = p.cards().first().items;
            QCOMPARE(texts(items), QStringList({"old", "new", "older"}));
            QVERIFY(items.first().toMap().value("pinned").toBool());
            QVERIFY(!items.at(1).toMap().value("pinned").toBool());
        }
        QVERIFY(QFileInfo(file).permissions().testFlag(QFileDevice::ReadOwner));
        QVERIFY(!QFileInfo(file).permissions().testFlag(QFileDevice::ReadOther));
        ClipProvider again(file, 30, noBus());
        QCOMPARE(again.pins(), QStringList({"old"}));
        // Klipper gone, the pin still lists
        QCOMPARE(texts(again.cards().first().items), QStringList({"old"}));
        again.activate("clip/history", "unpin:" + clipKey("old"));
        QVERIFY(again.cards().isEmpty());
    }

    void aSecretSeenLaterLeavesTheList() {
        QTemporaryDir d;
        ClipProvider p(d.filePath("pins.json"), 30, noBus());
        p.applyHistory({"hunter2", "note"});
        QSignalSpy changed(&p, &Provider::cardsChanged);
        p.markSecret("hunter2");
        QCOMPARE(changed.count(), 1);
        QCOMPARE(texts(p.cards().first().items), QStringList({"note"}));
        p.applyHistory({"hunter2", "note", "x"});
        QCOMPARE(texts(p.cards().first().items), QStringList({"note", "x"}));
    }

    void unknownKeysDoNothing() {
        QTemporaryDir d;
        ClipProvider p(d.filePath("pins.json"), 30, noBus());
        p.applyHistory({"a"});
        QSignalSpy changed(&p, &Provider::cardsChanged);
        p.activate("clip/history", "pin:0000");
        p.activate("other/x", "pin:" + clipKey("a"));
        QCOMPARE(changed.count(), 0);
        QVERIFY(p.pins().isEmpty());
    }

    void sameHistoryIsNoUpdate() {
        QTemporaryDir d;
        ClipProvider p(d.filePath("pins.json"), 30, noBus());
        p.applyHistory({"a", "b"});
        QSignalSpy changed(&p, &Provider::cardsChanged);
        p.applyHistory({"a", "b"});
        QCOMPARE(changed.count(), 0);
    }
};

QTEST_GUILESS_MAIN(TstClip)
#include "tst_clip.moc"
