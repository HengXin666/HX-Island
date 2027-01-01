// The island's JSON state files across builds: a downgrade and an upgrade again keep data, a newer or broken file is
// never overwritten, an older one is kept before its first rewrite
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "core/state_json.h"
#include "providers/agenda_model.h"
#include "providers/clip_parse.h"
#include "providers/clip_provider.h"
#include "providers/shelf_store.h"

using namespace island;

namespace {

QByteArray readFile(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void writeFile(const QString &path, const QByteArray &bytes) {
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

QJsonObject json(const QString &path) { return QJsonDocument::fromJson(readFile(path)).object(); }

QStringList siblings(const QString &path, const QString &suffix) {
    const QFileInfo fi(path);
    return fi.absoluteDir().entryList({fi.fileName() + suffix}, QDir::Files);
}

QDBusConnection noBus() { return QDBusConnection(QStringLiteral("island-test-no-bus")); }

void pin(ClipProvider &p, const QString &text) {
    p.applyHistory({text});
    p.activate(QStringLiteral("clip/history"), QStringLiteral("pin:") + clipKey(text));
}

} // namespace

class TestStateFiles : public QObject {
    Q_OBJECT

private slots:
    void eachFileKeepsWhatANewerBuildAdded_data() {
        QTest::addColumn<int>("version");
        QTest::addColumn<QStringList>("keys");
        QTest::addColumn<QJsonObject>("data");
        QTest::newRow("todos") << agenda::kTodosVersion << agenda::kTodosKeys << agenda::todosToJson({});
        QTest::newRow("pins") << kPinsVersion << kPinsKeys << serializePins({QStringLiteral("a")});
        QTest::newRow("shelf") << kShelfVersion << kShelfKeys << serializeShelf({{QStringLiteral("/a"), 1}});
    }

    // upgrade -> downgrade -> upgrade: the newer build's extra key rides through this build's writes
    void eachFileKeepsWhatANewerBuildAdded() {
        QFETCH(int, version);
        QFETCH(QStringList, keys);
        QFETCH(QJsonObject, data);
        QTemporaryDir d;
        const QString path = d.filePath(QStringLiteral("state.json"));
        QJsonObject newer = data;
        newer.insert(QStringLiteral("version"), version);
        newer.insert(QStringLiteral("added"), QJsonObject{{QStringLiteral("x"), 1}});
        writeFile(path, QJsonDocument(newer).toJson());

        const StateRead r = readState(path, version, keys, "test");
        QVERIFY(!r.newer && !r.missing);
        QVERIFY(writeState(path, version, keys, data, "test"));
        const QJsonObject back = json(path);
        QCOMPARE(back.value(QStringLiteral("added")).toObject().value(QStringLiteral("x")).toInt(), 1);
        QCOMPARE(back.value(QStringLiteral("version")).toInt(), version);
        QCOMPARE(back.value(keys.first()), data.value(keys.first()));
        QVERIFY(!QFileInfo(path).permissions().testFlag(QFileDevice::ReadOther));
    }

    void pinsRideADowngradeAndUpgrade() {
        QTemporaryDir d;
        const QString path = d.filePath(QStringLiteral("pins.json"));
        writeFile(path, R"({"version":1,"pins":["kept"],"folders":["work"]})");
        {
            ClipProvider p(path, 30, noBus());
            QCOMPARE(p.pins(), QStringList({QStringLiteral("kept")}));
            pin(p, QStringLiteral("new"));
        }
        const QJsonObject o = json(path);
        QCOMPARE(o.value(QStringLiteral("folders")).toArray().first().toString(), QStringLiteral("work"));
        ClipProvider again(path, 30, noBus());
        QCOMPARE(again.pins(), QStringList({QStringLiteral("new"), QStringLiteral("kept")}));
    }

    void aNewerFileIsReadButNeverWritten() {
        QTemporaryDir d;
        const QString path = d.filePath(QStringLiteral("pins.json"));
        const QByteArray bytes = R"({"version":2,"pins":["from v2"],"tags":{}})";
        writeFile(path, bytes);
        ClipProvider p(path, 30, noBus());
        QCOMPARE(p.pins(), QStringList({QStringLiteral("from v2")}));
        pin(p, QStringLiteral("mine"));
        QCOMPARE(readFile(path), bytes);
        QCOMPARE(siblings(path, QStringLiteral(".v2.bak")).size(), 1);
    }

    void aBrokenFileIsMovedAsideNotOverwritten() {
        QTemporaryDir d;
        const QString path = d.filePath(QStringLiteral("todos.json"));
        const QByteArray bytes = R"({"version":1,"todos":[)";
        writeFile(path, bytes);
        const StateRead r = readState(path, agenda::kTodosVersion, agenda::kTodosKeys, "test");
        QVERIFY(agenda::todosFromJson(r.data).isEmpty());
        const QStringList aside = siblings(path, QStringLiteral(".corrupt-*"));
        QCOMPARE(aside.size(), 1);
        QCOMPARE(readFile(d.filePath(aside.first())), bytes);
        QVERIFY(writeState(path, agenda::kTodosVersion, agenda::kTodosKeys, agenda::todosToJson({}), "test"));
        QCOMPARE(readFile(d.filePath(aside.first())), bytes);
        QCOMPARE(json(path).value(QStringLiteral("version")).toInt(), agenda::kTodosVersion);
    }

    void aFileWithoutVersionIsKeptBeforeItsFirstRewrite() {
        QTemporaryDir d;
        const QString path = d.filePath(QStringLiteral("shelf.json"));
        const QByteArray bytes = R"({"items":[{"path":"/a","addedAt":3}]})";
        writeFile(path, bytes);
        const StateRead r = readState(path, kShelfVersion, kShelfKeys, "test");
        QCOMPARE(parseShelf(r.data).size(), 1);
        QVERIFY(writeState(path, kShelfVersion, kShelfKeys, serializeShelf(parseShelf(r.data)), "test"));
        QCOMPARE(readFile(path + QStringLiteral(".pre-v1")), bytes);
        QCOMPARE(json(path).value(QStringLiteral("version")).toInt(), kShelfVersion);
    }
};

QTEST_GUILESS_MAIN(TestStateFiles)
#include "tst_state_files.moc"
