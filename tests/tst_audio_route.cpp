// audio_route: the song bars listen to the output the playing player's stream is linked to (src/ui/audio_route.h)
#include <QtTest>

#include "ui/audio_route.h"

using namespace island;

namespace {
// the owner's machine on 2026-12-27: hxloli-studio pinned to HDMI while the configured default is a Bluetooth sink
PwGraph machine() {
    PwGraph g;
    g.clients.insert(87, {1245479, QStringLiteral("hxloli-studio")});
    g.clients.insert(90, {777, QStringLiteral("audiorelay")});
    g.nodes.insert(84, {QStringLiteral("Stream/Output/Audio"), QStringLiteral("hxloli-studio"), {}, 87});
    g.nodes.insert(99, {QStringLiteral("Audio/Sink"), QStringLiteral("alsa_output.analog-stereo"), {}, 0});
    g.nodes.insert(116, {QStringLiteral("Audio/Sink"), QStringLiteral("alsa_output.hdmi-stereo"), {}, 0});
    g.nodes.insert(200, {QStringLiteral("Audio/Sink"), QStringLiteral("bluez_output.5F_55"), {}, 0});
    g.links.insert(1, {84, 116});
    g.links.insert(2, {84, 116}); // one link per channel
    return g;
}
} // namespace

class TstAudioRoute : public QObject {
    Q_OBJECT
private slots:
    void findsThePlayersOutputByPid() {
        QCOMPARE(routedSink(machine(), {1245479, QStringLiteral("hxloli_studio")}), QStringLiteral("alsa_output.hdmi-stereo"));
    }

    void findsItByNameBeforeThePidIsKnown() {
        QCOMPARE(routedSink(machine(), {0, QStringLiteral("hxloli_studio")}), QStringLiteral("alsa_output.hdmi-stereo"));
    }

    void followsThePlayerWhenItMoves() {
        PwGraph g = machine();
        g.links.remove(1);
        g.links.remove(2);
        g.links.insert(3, {84, 200});
        QCOMPARE(routedSink(g, {1245479, QStringLiteral("hxloli_studio")}), QStringLiteral("bluez_output.5F_55"));
    }

    void anotherAppPlayingIsNotThePlayer() {
        PwGraph g = machine();
        g.nodes.insert(38, {QStringLiteral("Stream/Output/Audio"), QStringLiteral("audiorelay_source"), {}, 90});
        g.links.insert(4, {38, 99});
        QCOMPARE(routedSink(g, {1245479, QStringLiteral("hxloli_studio")}), QStringLiteral("alsa_output.hdmi-stereo"));
    }

    void aHelperProcessIsFoundByItsAppName() { // browsers play from a child process with another pid
        PwGraph g;
        g.clients.insert(5, {4242, QStringLiteral("Firefox")});
        g.nodes.insert(10, {QStringLiteral("Stream/Output/Audio"), QStringLiteral("AudioStream"), QStringLiteral("Firefox"), 5});
        g.nodes.insert(11, {QStringLiteral("Audio/Sink"), QStringLiteral("usb-dac"), {}, 0});
        g.links.insert(1, {10, 11});
        QCOMPARE(routedSink(g, {1000, QStringLiteral("firefox.instance_1_42")}), QStringLiteral("usb-dac"));
    }

    void noStreamYetMeansTheDefault() {
        PwGraph g = machine();
        g.links.clear();
        QCOMPARE(routedSink(g, {1245479, QStringLiteral("hxloli_studio")}), QString());
        QCOMPARE(routedSink(machine(), {}), QString());
    }
};

QTEST_GUILESS_MAIN(TstAudioRoute)
#include "tst_audio_route.moc"
