// osd: each system event becomes the right short-lived card, the sources turn raw readings into events only on a
// real change (never for the first reading), a kind turned off in config never shows, and the card goes away by
// itself leaving no timer running
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <linux/input.h>

#include "core/icons.h"
#include "providers/osd_provider.h"
#include "providers/osd_sources.h"

using namespace island;
using namespace Qt::Literals::StringLiterals;

Q_DECLARE_METATYPE(island::OsdEvent)

namespace {

QList<OsdEvent> collect(OsdSource &s, const std::function<void()> &act) {
    QList<OsdEvent> out;
    auto c = QObject::connect(&s, &OsdSource::event, &s, [&out](const OsdEvent &e) { out.append(e); });
    act();
    QObject::disconnect(c);
    return out;
}

} // namespace

class TstOsd : public QObject {
    Q_OBJECT

private slots:
    void eventToCard_data() {
        QTest::addColumn<OsdEvent>("event");
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("icon");
        QTest::addColumn<QString>("value");
        QTest::addColumn<double>("progress");
        QTest::addColumn<int>("urgency");
        using K = OsdKind;
        QTest::newRow("volume") << OsdEvent{K::Volume, 45, false, "扬声器", {}} << u"音量"_s << u"volume-1"_s << u"45%"_s << 0.45 << 1;
        QTest::newRow("volume loud") << OsdEvent{K::Volume, 120, false, "扬声器", {}} << u"音量"_s << u"volume-2"_s << u"120%"_s << 1.0 << 1;
        QTest::newRow("volume low") << OsdEvent{K::Volume, 10, false, {}, {}} << u"音量"_s << u"volume"_s << u"10%"_s << 0.1 << 1;
        QTest::newRow("volume zero") << OsdEvent{K::Volume, 0, false, {}, {}} << u"音量"_s << u"volume-x"_s << u"0%"_s << 0.0 << 1;
        QTest::newRow("muted") << OsdEvent{K::Volume, 60, true, "扬声器", {}} << u"已静音"_s << u"volume-x"_s << u""_s << 0.0 << 1;
        QTest::newRow("brightness") << OsdEvent{K::Brightness, 80, false, "Mi Monitor", {}} << u"亮度"_s << u"sun"_s << u"80%"_s << 0.8 << 1;
        QTest::newRow("dim") << OsdEvent{K::Brightness, 20, false, {}, {}} << u"亮度"_s << u"sun-dim"_s << u"20%"_s << 0.2 << 1;
        QTest::newRow("caps on") << OsdEvent{K::CapsLock, -1, true, {}, {}} << u"大写锁定已开"_s << u"arrow-big-up-dash"_s << u""_s << -1.0 << 1;
        QTest::newRow("caps off") << OsdEvent{K::CapsLock, -1, false, {}, {}} << u"大写锁定已关"_s << u"arrow-big-up"_s << u""_s << -1.0 << 1;
        QTest::newRow("num on") << OsdEvent{K::NumLock, -1, true, {}, {}} << u"数字锁定已开"_s << u"hash"_s << u""_s << -1.0 << 1;
        QTest::newRow("pinyin") << OsdEvent{K::InputMethod, -1, false, "拼音", "pinyin"} << u"拼音"_s << u"languages"_s << u""_s << -1.0 << 1;
        QTest::newRow("keyboard") << OsdEvent{K::InputMethod, -1, false, "英语 (美国)", "keyboard-us"} << u"英语 (美国)"_s << u"keyboard"_s << u""_s << -1.0 << 1;
        QTest::newRow("plugged") << OsdEvent{K::Power, 76, true, {}, {}} << u"已接通电源"_s << u"plug-zap"_s << u"76%"_s << 0.76 << 1;
        QTest::newRow("on battery") << OsdEvent{K::Power, 76, false, {}, {}} << u"正在使用电池"_s << u"battery-full"_s << u"76%"_s << 0.76 << 1;
        QTest::newRow("on battery half") << OsdEvent{K::Power, 40, false, {}, {}} << u"正在使用电池"_s << u"battery-medium"_s << u"40%"_s << 0.4 << 1;
        QTest::newRow("desktop unplugged") << OsdEvent{K::Power, -1, false, {}, {}} << u"正在使用电池"_s << u"battery"_s << u""_s << -1.0 << 1;
        QTest::newRow("low battery") << OsdEvent{K::LowBattery, 9, false, {}, {}} << u"电量低"_s << u"battery-low"_s << u"9%"_s << 0.09 << 2;
        QTest::newRow("critical") << OsdEvent{K::LowBattery, 4, false, {}, {}} << u"电量严重不足"_s << u"battery-low"_s << u"4%"_s << 0.04 << 2;
        QTest::newRow("headset") << OsdEvent{K::Bluetooth, 80, true, "WH-1000XM4", "audio-headset"} << u"WH-1000XM4 已连接"_s << u"headphones"_s << u"80%"_s << 0.8 << 1;
        QTest::newRow("mouse no level") << OsdEvent{K::Bluetooth, -1, true, "MX Master", "input-mouse"} << u"MX Master 已连接"_s << u"mouse"_s << u""_s << -1.0 << 1;
        QTest::newRow("pad") << OsdEvent{K::Bluetooth, 55, true, "手柄", "input-gaming"} << u"手柄 已连接"_s << u"gamepad-2"_s << u"55%"_s << 0.55 << 1;
        QTest::newRow("gone") << OsdEvent{K::Bluetooth, -1, false, "WH-1000XM4", "audio-headset"} << u"WH-1000XM4 已断开"_s << u"bluetooth-off"_s << u""_s << -1.0 << 1;
        QTest::newRow("bt low") << OsdEvent{K::BluetoothLow, 15, true, "WH-1000XM4", "audio-headset"} << u"WH-1000XM4 电量低"_s << u"headphones"_s << u"15%"_s << 0.15 << 2;
    }

    void eventToCard() {
        QFETCH(OsdEvent, event);
        const Card c = osdCard(event, 1234);
        QCOMPARE(c.id, QString::fromLatin1(kOsdCardId));
        QCOMPARE(c.provider, QStringLiteral("osd"));
        QCOMPARE(c.kind, QStringLiteral("osd"));
        QCOMPARE(c.updatedAt, qint64(1234));
        QTEST(c.title, "title");
        QTEST(c.icon, "icon");
        QTEST(c.value, "value");
        QTEST(c.progress, "progress");
        QTEST(c.urgency, "urgency");
        QVERIFY2(icon::osd().contains(c.icon), qPrintable(c.icon)); // so tst_icons checks it draws
    }

    void detailForThePill() {
        using K = OsdKind;
        const auto d = [](const OsdEvent &e) { return osdCard(e, 0).detail; };
        QCOMPARE(d({K::Volume, 45, false, "扬声器", {}}).value(u"osd"_s).toString(), u"volume"_s);
        QCOMPARE(d({K::Volume, 45, false, "扬声器", {}}).value(u"level"_s).toInt(), 45);
        QCOMPARE(d({K::Volume, 60, true, {}, {}}).value(u"osd"_s).toString(), u"mute"_s);
        QCOMPARE(d({K::Brightness, 100, false, {}, {}}).value(u"osd"_s).toString(), u"brightness"_s);
        QCOMPARE(d({K::CapsLock, -1, true, {}, {}}).value(u"name"_s).toString(), u"大写锁定"_s);
        QCOMPARE(d({K::NumLock, -1, false, {}, {}}).value(u"name"_s).toString(), u"数字锁定"_s);
        QCOMPARE(d({K::Power, 0, false, {}, {}}).value(u"level"_s).toInt(), 0);
        QCOMPARE(d({K::LowBattery, 4, false, {}, {}}).value(u"osd"_s).toString(), u"battery"_s);
        const auto bt = d({K::Bluetooth, 100, true, "Sony WH-1000XM5 Wireless Noise Cancelling", "audio-headset"});
        QCOMPARE(bt.value(u"name"_s).toString(), u"Sony WH-1000XM5 Wireless Noise Cancelling"_s);
        QCOMPARE(bt.value(u"state"_s).toString(), u"已连接"_s);
        QCOMPARE(d({K::Bluetooth, -1, false, "MX", "input-mouse"}).value(u"state"_s).toString(), u"已断开"_s);
        QCOMPARE(d({K::BluetoothLow, 8, true, "MX", "input-mouse"}).value(u"state"_s).toString(), u"电量低"_s);
    }

    void inputMethodBadge() {
        QCOMPARE(imBadge(u"keyboard-us"_s, u"英语 (美国)"_s), u"EN"_s);
        QCOMPARE(imBadge(u"keyboard-de-neo"_s, u"德语 (Neo 2)"_s), u"DE"_s);
        QCOMPARE(imBadge(u"pinyin"_s, u"拼音"_s), u"中"_s);
        QCOMPARE(imBadge(u"rime"_s, u"Rime"_s), u"中"_s);
        QCOMPARE(imBadge(u"mozc"_s, u"Mozc"_s), u"あ"_s);
        QCOMPARE(imBadge(u"hangul"_s, u"Hangul"_s), u"한"_s);
        QCOMPARE(imBadge(u"unikey"_s, u"Unikey"_s), u"Un"_s);
        QCOMPARE(imBadge(QString(), QString()), u"Aa"_s);
        QCOMPARE(osdCard({OsdKind::InputMethod, -1, false, "微信拼音", "wechat-pinyin"}, 0).detail.value(u"badge"_s).toString(), u"中"_s);
    }

    void lingerAndSettings() {
        QCOMPARE(osdLingerMs(OsdKind::Volume, 1500), 1500);
        QCOMPARE(osdLingerMs(OsdKind::CapsLock, 1500), 1500);
        QCOMPARE(osdLingerMs(OsdKind::Bluetooth, 1500), 3000);
        QCOMPARE(osdSetting(OsdKind::NumLock), QStringLiteral("locks"));
        QCOMPARE(osdSetting(OsdKind::LowBattery), QStringLiteral("power"));
        QCOMPARE(osdSetting(OsdKind::BluetoothLow), QStringLiteral("bluetooth"));
    }

    void pactlLines() {
        QCOMPARE(parsePactlEvent("Event 'change' on sink #56\n"), PaChange::Sink);
        QCOMPARE(parsePactlEvent("Event 'change' on server #-1\n"), PaChange::Server);
        QCOMPARE(parsePactlEvent("Event 'change' on sink-input #91\n"), PaChange::None);
        QCOMPARE(parsePactlEvent("Event 'new' on sink #57\n"), PaChange::None);
        QCOMPARE(parsePactlEvent("Event 'change' on source #3\n"), PaChange::None);
    }

    void pactlSinks() {
        const QByteArray json = R"([
            {"index":32,"name":"alsa_output.pci.analog-stereo","description":"Built-in Audio 模拟立体声","mute":false,
             "volume":{"front-left":{"value":29491,"value_percent":"45%","db":"-20.81 dB"},
                       "front-right":{"value":32768,"value_percent":"50%","db":"-18.06 dB"}}},
            {"index":33,"name":"bluez_output.5F_55.1","mute":true,
             "volume":{"mono":{"value":65536,"value_percent":"100%","db":"0.00 dB"}}},
            {"index":34,"description":"no name"}])";
        const auto sinks = parsePactlSinks(json);
        QCOMPARE(sinks.size(), 2);
        QCOMPARE(sinks[0], (PaSink{"alsa_output.pci.analog-stereo", "Built-in Audio 模拟立体声", 50, false}));
        QCOMPARE(sinks[1], (PaSink{"bluez_output.5F_55.1", "bluez_output.5F_55.1", 100, true}));
        QVERIFY(parsePactlSinks("not json").isEmpty());
    }

    void volumeOnlyOnARealChange() {
        PactlVolume v(QStringLiteral("/nonexistent/pactl"));
        const QList<PaSink> at45{{"spk", "扬声器", 45, false}, {"hdmi", "HDMI", 80, false}};
        QVERIFY(collect(v, [&] { v.take("spk", at45); }).isEmpty()); // baseline
        QVERIFY(collect(v, [&] { v.take("spk", at45); }).isEmpty()); // a sink change that moved nothing
        auto got = collect(v, [&] { v.take("spk", {{"spk", "扬声器", 50, false}}); });
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0], (OsdEvent{OsdKind::Volume, 50, false, "扬声器", {}}));
        got = collect(v, [&] { v.take("spk", {{"spk", "扬声器", 50, true}}); });
        QCOMPARE(got.size(), 1);
        QVERIFY(got[0].on);
        // headphones became the default: their level is a new baseline, not an event
        QVERIFY(collect(v, [&] { v.take("hdmi", at45); }).isEmpty());
        QCOMPARE(collect(v, [&] { v.take("hdmi", {{"hdmi", "HDMI", 30, false}}); }).size(), 1);
    }

    void volumeThroughPactl() {
        // a stand-in pactl: subscribe reports one sink change a moment after starting, list reads the level file
        QTemporaryDir dir;
        const QString level = dir.filePath("level"), pactl = dir.filePath("pactl");
        auto write = [](const QString &path, const QByteArray &text) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(text);
        };
        write(level, "45");
        write(pactl, "#!/bin/sh\n"
                     "case \"$1\" in\n"
                     "subscribe) sleep 1.2; echo \"Event 'change' on sink #1\"; exec sleep 30 ;;\n"
                     "get-default-sink) echo spk ;;\n"
                     "*) printf '[{\"name\":\"spk\",\"description\":\"扬声器\",\"mute\":false,"
                     "\"volume\":{\"mono\":{\"value_percent\":\"%s%%\"}}}]' \"$(cat " + level.toUtf8() + ")\" ;;\n"
                     "esac\n");
        QFile::setPermissions(pactl, QFile::permissions(pactl) | QFileDevice::ExeOwner);
        PactlVolume v(pactl);
        QList<OsdEvent> got;
        connect(&v, &OsdSource::event, this, [&got](const OsdEvent &e) { got.append(e); });
        QTest::qWait(700); // the baseline (45 %) is read, the subscriber still quiet
        QVERIFY(got.isEmpty());
        write(level, "60");
        QTRY_COMPARE_WITH_TIMEOUT(got.size(), 1, 3000);
        QCOMPARE(got[0], (OsdEvent{OsdKind::Volume, 60, false, "扬声器", {}}));
    }

    void lockKeysDedupeAcrossKeyboards() {
        LockLeds leds(QStringLiteral("/nonexistent/input"));
        QVERIFY(collect(leds, [&] { leds.take(LED_CAPSL, false); }).isEmpty()); // baseline
        auto got = collect(leds, [&] {
            leds.take(LED_CAPSL, true); // every keyboard reports the same change
            leds.take(LED_CAPSL, true);
            leds.take(LED_SCROLLL, true);
        });
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0], (OsdEvent{OsdKind::CapsLock, -1, true, {}, {}}));
        leds.take(LED_NUML, true);
        got = collect(leds, [&] { leds.take(LED_NUML, false); });
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0].kind, OsdKind::NumLock);
    }

    void inputMethodOnlyOnASwitch() {
        FcitxIm im; // no session bus in the test: no monitor, take() only
        QVERIFY(collect(im, [&] { im.take("拼音", "pinyin"); }).isEmpty());
        QVERIFY(collect(im, [&] { im.take("拼音", "pinyin"); }).isEmpty());
        const auto got = collect(im, [&] { im.take("英语 (美国)", "keyboard-us"); });
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0], (OsdEvent{OsdKind::InputMethod, -1, false, "英语 (美国)", "keyboard-us"}));
    }

    void brightnessPercentOfItsDisplay() {
        ScreenBrightness b(QDBusConnection(QStringLiteral("none")));
        QVERIFY(collect(b, [&] { b.take("display0", 5000); }).isEmpty()); // max not known yet
    }

    void powerPlugAndLowBattery() {
        UPowerWatch u(QDBusConnection(QStringLiteral("none")));
        auto got = collect(u, [&] {
            u.takeDisplay({{"Percentage", 76.4}, {"WarningLevel", 1u}, {"IsPresent", true}});
            u.takeDaemon({{"OnBattery", false}}); // baseline
        });
        QVERIFY(got.isEmpty());
        got = collect(u, [&] { u.takeDaemon({{"OnBattery", true}}); });
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0], (OsdEvent{OsdKind::Power, 76, false, {}, {}}));
        got = collect(u, [&] {
            u.takeDisplay({{"Percentage", 9.0}, {"WarningLevel", 3u}});
            u.takeDisplay({{"Percentage", 8.0}, {"WarningLevel", 3u}}); // still low: once
        });
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0], (OsdEvent{OsdKind::LowBattery, 9, false, {}, {}}));
        got = collect(u, [&] { u.takeDaemon({{"OnBattery", false}}); });
        QCOMPARE(got.size(), 1);
        QVERIFY(got[0].on);
    }

    void bluetoothConnectThenItsBattery() {
        BluezWatch bz(QDBusConnection(QStringLiteral("none")));
        const QString dev = "/org/bluez/hci0/dev_5F_55_D9_03_34_1B";
        const QString d1 = "org.bluez.Device1", b1 = "org.bluez.Battery1";
        // already connected at start: nothing, not even when its battery is read
        const QString kb = "/org/bluez/hci0/dev_AA";
        auto got = collect(bz, [&] {
            bz.take(kb, d1, {{"Alias", "键盘"}, {"Icon", "input-keyboard"}, {"Connected", true}}, true, 1000);
            bz.take(kb, b1, {{"Percentage", 90}}, true, 1000);
            bz.take(dev, d1, {{"Alias", "WH-1000XM4"}, {"Icon", "audio-headset"}, {"Connected", false}}, true, 1000);
        });
        QVERIFY(got.isEmpty());
        got = collect(bz, [&] {
            bz.take(dev, d1, {{"Connected", true}}, false, 5000);
            bz.take(dev, b1, {{"Percentage", 80}}, true, 6000); // Battery1 added a second later
        });
        QCOMPARE(got.size(), 2);
        QCOMPARE(got[0], (OsdEvent{OsdKind::Bluetooth, -1, true, "WH-1000XM4", "audio-headset"}));
        QCOMPARE(got[1], (OsdEvent{OsdKind::Bluetooth, 80, true, "WH-1000XM4", "audio-headset"}));
        got = collect(bz, [&] {
            bz.take(dev, b1, {{"Percentage", 50}}, false, 60000);
            bz.take(dev, b1, {{"Percentage", 19}}, false, 70000);
            bz.take(dev, b1, {{"Percentage", 18}}, false, 80000);
        });
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0].kind, OsdKind::BluetoothLow);
        QCOMPARE(got[0].percent, 19);
        got = collect(bz, [&] { bz.take(dev, d1, {{"Connected", false}}, false, 90000); });
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0], (OsdEvent{OsdKind::Bluetooth, -1, false, "WH-1000XM4", "audio-headset"}));
    }

    // 电脑电量 (general.show_battery): UPower's display device as the standing battery card, none on a desktop
    void batteryLevelCard() {
        UPowerWatch u(QDBusConnection(QStringLiteral("none")));
        QSignalSpy level(&u, &UPowerWatch::level);
        u.takeDisplay({{"Percentage", 76.4}, {"IsPresent", true}});
        u.takeDaemon({{"OnBattery", false}});
        QCOMPARE(level.count(), 2);
        QCOMPARE(level.last().at(0).toInt(), 76);
        QVERIFY(level.last().at(1).toBool()); // on mains: charging
        u.takeDisplay({{"Percentage", 76.2}}); // same percent: nothing
        QCOMPARE(level.count(), 2);
        auto cfg = Config::fromJson(R"({})");
        OsdProvider p(cfg, nullptr, false);
        p.setBattery(76, true);
        QCOMPARE(p.cards().size(), 1);
        QCOMPARE(p.cards()[0].id, QStringLiteral("battery"));
        QCOMPARE(p.cards()[0].kind, QStringLiteral("battery"));
        QCOMPARE(p.cards()[0].progress, 0.76);
        p.show({OsdKind::Volume, 40, false, "扬声器", {}}); // a notice beside it
        QCOMPARE(p.cards().size(), 2);
        p.setBattery(-1, false); // a desktop
        QCOMPARE(p.cards().size(), 1);
        QCOMPARE(p.cards()[0].kind, QStringLiteral("osd"));
    }

    void cardComesAndGoesByItself() {
        auto cfg = Config::fromJson(R"({"providers":{"osd":{"linger_ms":200}}})");
        OsdProvider p(cfg, nullptr, false);
        QSignalSpy changed(&p, &Provider::cardsChanged);
        QVERIFY(p.cards().isEmpty());
        p.show({OsdKind::Volume, 40, false, "扬声器", {}});
        QCOMPARE(p.cards().size(), 1);
        QCOMPARE(p.cards()[0].value, QStringLiteral("40%"));
        QTest::qWait(120);
        p.show({OsdKind::CapsLock, -1, true, {}, {}}); // the newer one replaces it and restarts the linger
        QCOMPARE(p.cards().size(), 1);
        QCOMPARE(p.cards()[0].title, QStringLiteral("大写锁定已开"));
        QTest::qWait(120);
        QCOMPARE(p.cards().size(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(p.cards().isEmpty(), 1000);
        QCOMPARE(changed.count(), 3);
        for (const QTimer *t : p.findChildren<QTimer *>())
            QVERIFY2(!t->isActive(), "idle with a running timer");
    }

    void kindTurnedOff() {
        auto cfg = Config::fromJson(R"({"providers":{"osd":{"locks":false,"bluetooth":false}}})");
        OsdProvider p(cfg, nullptr, false);
        QVERIFY(!p.enabled(OsdKind::CapsLock));
        QVERIFY(!p.enabled(OsdKind::NumLock));
        QVERIFY(p.enabled(OsdKind::Volume));
        p.show({OsdKind::CapsLock, -1, true, {}, {}});
        p.show({OsdKind::BluetoothLow, 10, true, "XM4", {}});
        QVERIFY(p.cards().isEmpty());
        QVERIFY(Config::defaults().enabled("osd"));
        QCOMPARE(Config::defaults().integer("osd", "linger_ms", 0), 1500);
    }

    void inputMethodNotForAFocusChange() {
        OsdProvider p(Config::defaults(), nullptr, false);
        p.focusMoved();
        p.show({OsdKind::InputMethod, -1, false, "拼音", "pinyin"}); // right after a focus change: that window's IM
        QTest::qWait(OsdProvider::kFocusQuietMs + 150);
        QVERIFY(p.cards().isEmpty());
        p.show({OsdKind::InputMethod, -1, false, "英语", "keyboard-us"});
        QTest::qWait(50);
        p.focusMoved(); // focus moved just after: the change came with it
        QTest::qWait(OsdProvider::kFocusQuietMs + 150);
        QVERIFY(p.cards().isEmpty());
        QTest::qWait(OsdProvider::kFocusQuietMs);
        p.show({OsdKind::InputMethod, -1, false, "拼音", "pinyin"}); // the user's own switch
        QTRY_COMPARE_WITH_TIMEOUT(p.cards().size(), 1, 1000);
        QCOMPARE(p.cards()[0].title, QStringLiteral("拼音"));
    }
};

QTEST_GUILESS_MAIN(TstOsd)
#include "tst_osd.moc"
