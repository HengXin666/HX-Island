// voice: the speaking meter, card lifetime (appears on first datagram, leaves 600 ms after the last), real socket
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
    // speech: rises within a few frames, a single loud click does not count, silence reads as zero
    void meterSeparatesSpeechFromSilence() {
        island::SpeechMeter m;
        m.feed(QByteArray(25, char(8))); // room noise, half a second
        QVERIFY(!m.speaking);
        QCOMPARE(m.level(), 0.0);
        m.feed(QByteArray(1, char(255))); // one click
        QVERIFY(!m.speaking);
        m.feed(QByteArray(5, char(180))); // speech, 100 ms
        QVERIFY(m.speaking);
        QVERIFY(m.level() > 0.4);
        double prev = m.level(), maxFall = 0;
        for (int i = 0; i < 10; ++i) { // a 200 ms pause between words: still speaking, sinking smoothly
            m.feed(QByteArray(1, char(5)));
            maxFall = qMax(maxFall, prev - m.level());
            prev = m.level();
        }
        QVERIFY(m.speaking);
        QVERIFY(maxFall < 0.05);
        m.feed(QByteArray(50, char(5))); // a second of quiet
        QVERIFY(!m.speaking);
        QCOMPARE(m.level(), 0.0);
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
        QVERIFY(levels.count() >= 1);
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
        const char frames[] = {10, 90, 120, char(200), char(220), char(210)};
        QCOMPARE(::sendto(fd, frames, sizeof(frames), 0, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)),
                 ssize_t(sizeof(frames)));
        ::close(fd);
        QVERIFY(cards.wait(2000));
        QCOMPARE(v.cards().size(), 1);
        QVERIFY(v.cards()[0].level > 0.3); // speech, smoothed
    }
};

QTEST_GUILESS_MAIN(TstVoice)
#include "tst_voice.moc"
