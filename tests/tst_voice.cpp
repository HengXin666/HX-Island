// voice: datagram level, card lifetime (appears on first datagram, leaves 600 ms after the last), real socket
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "providers/voice_provider.h"

using island::VoiceProvider;

class TstVoice : public QObject {
    Q_OBJECT
private slots:
    void datagramLevelIsLoudestFrame() {
        QCOMPARE(island::levelFromDatagram(QByteArray("\x00\x10\xff\x20", 4)), 1.0);
        QCOMPARE(island::levelFromDatagram(QByteArray(3, '\0')), 0.0);
        QCOMPARE(island::levelFromDatagram({}), 0.0);
        QVERIFY(qAbs(island::levelFromDatagram(QByteArray(1, char(51))) - 0.2) < 1e-9);
    }

    void cardLivesWhileDatagramsFlow() {
        VoiceProvider v(QString(), 600);
        QSignalSpy cards(&v, &island::Provider::cardsChanged);
        QSignalSpy levels(&v, &island::Provider::levelChanged);
        v.ingest(QByteArray(1, char(128)));
        QCOMPARE(cards.count(), 1);
        QCOMPARE(v.cards().size(), 1);
        QCOMPARE(v.cards()[0].urgency, 2);
        QCOMPARE(v.cards()[0].kind, QString("voice"));
        for (int i = 0; i < 5; ++i) {
            QTest::qWait(100);
            v.ingest(QByteArray(1, char(200)));
        }
        QCOMPARE(cards.count(), 1);
        QCOMPARE(levels.count(), 5);
        QCOMPARE(levels.last().at(0).toString(), QString("voice/recording"));
        QElapsedTimer t;
        t.start();
        QTest::qWait(400);
        QCOMPARE(v.cards().size(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(v.cards().size(), 0, 2000);
        QVERIFY(t.elapsed() >= 590);
        QCOMPARE(cards.count(), 2);
    }

    void receivesOnBoundSocket() {
        QTemporaryDir dir;
        const QString path = dir.filePath("level.sock");
        VoiceProvider v(path, 600);
        QVERIFY(v.isBound());
        QSignalSpy cards(&v, &island::Provider::cardsChanged);
        const int fd = ::socket(AF_UNIX, SOCK_DGRAM, 0);
        sockaddr_un addr{};
        addr.sun_family = AF_UNIX;
        const QByteArray native = QFile::encodeName(path);
        memcpy(addr.sun_path, native.constData(), size_t(native.size()));
        const char frames[] = {10, 90, 30};
        QCOMPARE(::sendto(fd, frames, sizeof(frames), 0, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)),
                 ssize_t(sizeof(frames)));
        ::close(fd);
        QVERIFY(cards.wait(2000));
        QCOMPARE(v.cards().size(), 1);
        QVERIFY(qAbs(v.cards()[0].level - 90 / 255.0) < 1e-9);
    }
};

QTEST_GUILESS_MAIN(TstVoice)
#include "tst_voice.moc"
