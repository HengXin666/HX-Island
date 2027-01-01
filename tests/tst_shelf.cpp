// shelf: dropped files are kept as references across restarts, removing one never touches the file
#include <QDBusMessage>
#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "core/provider_hub.h"
#include "providers/shelf_provider.h"

using namespace island;

namespace {

QString touch(const QTemporaryDir &d, const QString &name) {
    QFile f(d.filePath(name));
    if (f.open(QIODevice::WriteOnly))
        f.write("x");
    return f.fileName();
}

QString uris(const QStringList &paths) {
    QStringList lines;
    for (const QString &p : paths)
        lines.append(QUrl::fromLocalFile(p).toString());
    return lines.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n");
}

} // namespace

class TstShelf : public QObject {
    Q_OBJECT
private slots:
    void uriListSkipsCommentsAndBlankLines() {
        const auto urls =
            parseUriList(QStringLiteral("# from dolphin\r\nfile:///home/a/%E5%9B%BE.png\r\n\r\nhttps://x.org/y\n"));
        QCOMPARE(urls.size(), 2);
        QCOMPARE(urls.at(0).toLocalFile(), QStringLiteral("/home/a/图.png"));
    }

    void addPutsTheDropOnTopAndMovesRepeatsUp() {
        QList<ShelfItem> s = addToShelf({}, {QUrl::fromLocalFile("/a/1"), QUrl::fromLocalFile("/a/2")}, 10);
        s = addToShelf(s, {QUrl::fromLocalFile("/a/3"), QUrl::fromLocalFile("/a/1"), QUrl("https://x.org/f")}, 20);
        QStringList paths;
        for (const auto &i : s)
            paths.append(i.path);
        QCOMPARE(paths, QStringList({"/a/3", "/a/1", "/a/2"}));
        QCOMPARE(s.at(1).addedAt, 20);
    }

    void fileRoundTripsAndRejectsJunk() {
        const QList<ShelfItem> items{{"/home/a/b c.png", 5}, {"/tmp/d", 4}};
        QCOMPARE(parseShelf(serializeShelf(items)), items);
        QVERIFY(parseShelf({}).isEmpty());
        const auto doc = QJsonDocument::fromJson(R"({"items":[{"path":"rel/x"},{"path":"/a"},{"path":"/a/"}]})");
        QCOMPARE(parseShelf(doc.object()).size(), 1);
    }

    void dropsPersistAcrossRestarts() {
        QTemporaryDir d;
        const QString a = touch(d, "a.png"), b = touch(d, "b.txt");
        const QString file = d.filePath("state/shelf.json");
        {
            ShelfProvider p(file);
            QVERIFY(p.cards().isEmpty()); // an empty shelf shows nothing
            QSignalSpy changed(&p, &Provider::cardsChanged);
            p.activate("shelf/files", "add:" + uris({a, b}));
            QCOMPARE(changed.count(), 1);
            QCOMPARE(p.items().size(), 2);
        }
        ShelfProvider again(file);
        QCOMPARE(again.items().size(), 2);
        const Card c = again.cards().value(0);
        QCOMPARE(c.kind, QStringLiteral("shelf"));
        QCOMPARE(c.value, QStringLiteral("2 个文件"));
        QCOMPARE(c.items.size(), 2);
        const QVariantMap first = c.items.at(0).toMap();
        QCOMPARE(first.value("key").toString(), a);
        QCOMPARE(first.value("name").toString(), QStringLiteral("a.png"));
        QCOMPARE(first.value("icon").toString(), QStringLiteral("image"));
        QCOMPARE(first.value("url").toString(), QUrl::fromLocalFile(a).toString());
        QVERIFY(first.value("exists").toBool());
        // the tile shows the picture itself first, then the theme's mime icon, then the glyph
        QVERIFY(first.value("art").toString().startsWith(QUrl::fromLocalFile(a).toString() + "|app:"));
        QVERIFY(first.value("art").toString().endsWith("|image"));
        QCOMPARE(first.value("ext").toString(), QStringLiteral("PNG"));
        QCOMPARE(first.value("size").toLongLong(), QFileInfo(a).size());
        const QVariantMap second = c.items.at(1).toMap();
        QVERIFY(!second.value("art").toString().startsWith("file:")); // only images get a thumbnail
    }

    void removeKeepsTheFileAndOnlyActsOnShelfPaths() {
        QTemporaryDir d;
        const QString a = touch(d, "a.bin"), b = touch(d, "b.bin"), other = touch(d, "other.bin");
        ShelfProvider p(d.filePath("shelf.json"));
        p.activate("shelf/files", "add:" + uris({a, b}));
        p.activate("shelf/files", "remove:" + a + "\n" + other);
        QCOMPARE(p.items().size(), 1);
        QCOMPARE(p.items().first().path, b);
        QVERIFY(QFile::exists(a));
        QVERIFY(QFile::exists(other));
        p.activate("shelf/files", "clear");
        QVERIFY(p.cards().isEmpty());
        QVERIFY(QFile::exists(b));
        ShelfProvider again(d.filePath("shelf.json"));
        QVERIFY(again.items().isEmpty());
    }

    void aMissingFileShowsWhenTheIslandOpens() {
        QTemporaryDir d;
        const QString a = touch(d, "a.txt");
        ShelfProvider p(d.filePath("shelf.json"));
        p.activate("shelf/files", "add:" + uris({a}));
        QFile::remove(a);
        QSignalSpy changed(&p, &Provider::cardsChanged);
        p.setExpanded(true);
        QCOMPARE(changed.count(), 1);
        QVERIFY(!p.cards().first().items.first().toMap().value("exists").toBool());
        p.setExpanded(true);
        QCOMPARE(changed.count(), 1); // nothing new: no update
    }

    void revealAsksTheFileManager() {
        const QDBusMessage m = ShelfProvider::showItemsMessage({"/home/a/图 1.png"});
        QCOMPARE(m.service(), QStringLiteral("org.freedesktop.FileManager1"));
        QCOMPARE(m.member(), QStringLiteral("ShowItems"));
        QCOMPARE(m.arguments().at(0).toStringList(), QStringList({"file:///home/a/%E5%9B%BE%201.png"}));
        QCOMPARE(m.arguments().at(1).toString(), QString());
    }

    void aDropReachesAnEmptyShelfThroughTheHub() {
        QTemporaryDir d;
        const QString a = touch(d, "a.txt");
        ProviderHub hub;
        auto *p = new ShelfProvider(d.filePath("shelf.json"));
        hub.addProvider(p);
        QCOMPARE(hub.count(), 0);
        hub.activate("shelf/files", "add:" + uris({a}));
        QCOMPARE(hub.count(), 1);
        QCOMPARE(hub.data(hub.index(0), ProviderHub::ItemsRole).toList().size(), 1);
    }
};

QTEST_GUILESS_MAIN(TstShelf)
#include "tst_shelf.moc"
