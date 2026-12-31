// OsdEvent -> the island card, and the pactl output the volume source reads
#include "osd_event.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace island {

namespace {

QString pct(int p) { return p < 0 ? QString() : QString::number(p) + QLatin1Char('%'); }
double fraction(int p) { return p < 0 ? -1.0 : qBound(0.0, p / 100.0, 1.0); }

QString volumeGlyph(int p, bool muted) {
    if (muted || p == 0)
        return QStringLiteral("volume-x");
    if (p < 34)
        return QStringLiteral("volume");
    return p < 67 ? QStringLiteral("volume-1") : QStringLiteral("volume-2");
}

} // namespace

QString osdSetting(OsdKind kind) {
    switch (kind) {
    case OsdKind::Volume: return QStringLiteral("volume");
    case OsdKind::Brightness: return QStringLiteral("brightness");
    case OsdKind::CapsLock:
    case OsdKind::NumLock: return QStringLiteral("locks");
    case OsdKind::InputMethod: return QStringLiteral("input_method");
    case OsdKind::Power:
    case OsdKind::LowBattery: return QStringLiteral("power");
    case OsdKind::Bluetooth:
    case OsdKind::BluetoothLow: return QStringLiteral("bluetooth");
    }
    return {};
}

int osdLingerMs(OsdKind kind, int baseMs) {
    switch (kind) {
    case OsdKind::Power:
    case OsdKind::LowBattery:
    case OsdKind::Bluetooth:
    case OsdKind::BluetoothLow: return baseMs * 2;
    default: return baseMs;
    }
}

QString batteryGlyph(int p) {
    if (p < 0)
        return QStringLiteral("battery");
    if (p <= 20)
        return QStringLiteral("battery-low");
    return p <= 60 ? QStringLiteral("battery-medium") : QStringLiteral("battery-full");
}

QString bluezGlyph(const QString &icon, bool connected) {
    if (!connected)
        return QStringLiteral("bluetooth-off");
    if (icon.startsWith(QLatin1String("audio-")))
        return QStringLiteral("headphones");
    if (icon == QLatin1String("input-mouse") || icon == QLatin1String("input-tablet"))
        return QStringLiteral("mouse");
    if (icon == QLatin1String("input-keyboard"))
        return QStringLiteral("keyboard");
    if (icon == QLatin1String("input-gaming"))
        return QStringLiteral("gamepad-2");
    return QStringLiteral("bluetooth-connected");
}

QString imBadge(const QString &uniqueName, const QString &name) {
    // fcitx5 unique names: "keyboard-us", "keyboard-de-neo", "pinyin", "rime", "mozc", "hangul", ...
    if (uniqueName.startsWith(QLatin1String("keyboard-"))) {
        const QString layout = uniqueName.mid(9).section(QLatin1Char('-'), 0, 0);
        return layout == QLatin1String("us") || layout == QLatin1String("gb") ? QStringLiteral("EN")
                                                                              : layout.left(2).toUpper();
    }
    static const QStringList japanese = {u"mozc"_s, u"anthy"_s, u"skk"_s, u"kkc"_s};
    static const QStringList korean = {u"hangul"_s};
    if (japanese.contains(uniqueName))
        return QStringLiteral("あ");
    if (korean.contains(uniqueName))
        return QStringLiteral("한");
    for (const QChar ch : name)
        if (ch.script() == QChar::Script_Han)
            return QStringLiteral("中");
    static const QStringList chinese = {u"pinyin"_s, u"shuangpin"_s, u"rime"_s, u"wbx"_s, u"zhuyin"_s, u"chewing"_s};
    if (chinese.contains(uniqueName))
        return QStringLiteral("中");
    const QString letters = (name.isEmpty() ? uniqueName : name).left(2);
    return letters.isEmpty() ? QStringLiteral("Aa") : letters;
}

Card osdCard(const OsdEvent &e, qint64 now) {
    Card c;
    c.id = QString::fromLatin1(kOsdCardId);
    c.provider = QStringLiteral("osd");
    c.kind = QStringLiteral("osd");
    c.urgency = 1;
    c.updatedAt = now;
    c.subtitle = e.name;
    switch (e.kind) {
    case OsdKind::Volume:
        c.title = e.on ? QStringLiteral("已静音") : QStringLiteral("音量");
        c.icon = volumeGlyph(e.percent, e.on);
        c.value = e.on ? QString() : pct(e.percent);
        c.progress = e.on ? 0.0 : fraction(e.percent);
        c.detail = {{u"osd"_s, e.on ? u"mute"_s : u"volume"_s}};
        break;
    case OsdKind::Brightness:
        c.title = QStringLiteral("亮度");
        c.icon = e.percent >= 0 && e.percent < 50 ? QStringLiteral("sun-dim") : QStringLiteral("sun");
        c.value = pct(e.percent);
        c.progress = fraction(e.percent);
        c.detail = {{u"osd"_s, u"brightness"_s}};
        break;
    case OsdKind::CapsLock:
        c.title = e.on ? QStringLiteral("大写锁定已开") : QStringLiteral("大写锁定已关");
        c.icon = e.on ? QStringLiteral("arrow-big-up-dash") : QStringLiteral("arrow-big-up");
        c.active = e.on;
        c.detail = {{u"osd"_s, u"lock"_s}, {u"name"_s, u"大写锁定"_s}};
        break;
    case OsdKind::NumLock:
        c.title = e.on ? QStringLiteral("数字锁定已开") : QStringLiteral("数字锁定已关");
        c.icon = QStringLiteral("hash");
        c.active = e.on;
        c.detail = {{u"osd"_s, u"lock"_s}, {u"name"_s, u"数字锁定"_s}};
        break;
    case OsdKind::InputMethod:
        c.title = e.name;
        c.subtitle = QStringLiteral("输入法");
        c.icon = e.icon.startsWith(QLatin1String("keyboard-")) ? QStringLiteral("keyboard") : QStringLiteral("languages");
        c.detail = {{u"osd"_s, u"im"_s}, {u"badge"_s, imBadge(e.icon, e.name)}};
        break;
    case OsdKind::Power:
        c.title = e.on ? QStringLiteral("已接通电源") : QStringLiteral("正在使用电池");
        c.icon = e.on ? QStringLiteral("plug-zap") : batteryGlyph(e.percent);
        c.value = pct(e.percent);
        c.progress = fraction(e.percent);
        c.active = e.on;
        c.detail = {{u"osd"_s, u"power"_s}};
        break;
    case OsdKind::LowBattery:
        c.title = e.percent >= 0 && e.percent <= 5 ? QStringLiteral("电量严重不足") : QStringLiteral("电量低");
        c.icon = QStringLiteral("battery-low");
        c.value = pct(e.percent);
        c.progress = fraction(e.percent);
        c.urgency = 2;
        c.detail = {{u"osd"_s, u"battery"_s}};
        break;
    case OsdKind::Bluetooth:
        c.title = e.name + (e.on ? QStringLiteral(" 已连接") : QStringLiteral(" 已断开"));
        c.subtitle = QStringLiteral("蓝牙");
        c.icon = bluezGlyph(e.icon, e.on);
        c.value = e.on ? pct(e.percent) : QString();
        c.progress = e.on ? fraction(e.percent) : -1.0;
        c.active = e.on;
        c.detail = {{u"osd"_s, u"bt"_s}, {u"name"_s, e.name}, {u"state"_s, e.on ? u"已连接"_s : u"已断开"_s}};
        break;
    case OsdKind::BluetoothLow:
        c.title = e.name + QStringLiteral(" 电量低");
        c.subtitle = QStringLiteral("蓝牙");
        c.icon = bluezGlyph(e.icon, true);
        c.value = pct(e.percent);
        c.progress = fraction(e.percent);
        c.urgency = 2;
        c.detail = {{u"osd"_s, u"bt"_s}, {u"name"_s, e.name}, {u"state"_s, u"电量低"_s}};
        break;
    }
    c.detail.insert(u"level"_s, e.percent);
    return c;
}

PaChange parsePactlEvent(const QByteArray &line) {
    // only 'change' matters: a new or removed sink is followed by a server change when the default moves
    if (!line.startsWith("Event 'change' on "))
        return PaChange::None;
    const QByteArray what = line.mid(18);
    if (what.startsWith("sink #"))
        return PaChange::Sink;
    if (what.startsWith("server"))
        return PaChange::Server;
    return PaChange::None;
}

QList<PaSink> parsePactlSinks(const QByteArray &json) {
    QList<PaSink> out;
    static const QRegularExpression number(QStringLiteral("^(\\d+)"));
    for (const QJsonValue &v : QJsonDocument::fromJson(json).array()) {
        const QJsonObject o = v.toObject();
        PaSink s;
        s.name = o.value(QLatin1String("name")).toString();
        if (s.name.isEmpty())
            continue;
        s.description = o.value(QLatin1String("description")).toString(s.name);
        s.mute = o.value(QLatin1String("mute")).toBool();
        const QJsonObject channels = o.value(QLatin1String("volume")).toObject();
        for (auto it = channels.begin(); it != channels.end(); ++it) {
            const auto m = number.match(it.value().toObject().value(QLatin1String("value_percent")).toString());
            if (m.hasMatch())
                s.percent = qMax(s.percent, m.captured(1).toInt());
        }
        out.append(s);
    }
    return out;
}

} // namespace island
