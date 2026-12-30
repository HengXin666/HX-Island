// iCalendar reading: unfolding, properties, dates in their zones, recurrence expansion, de-duplication
#include "ics_parse.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QTimeZone>
#include <QXmlStreamReader>
#include <algorithm>

namespace island::ics {

namespace {

constexpr int kMaxSteps = 20000; // recurrence safety cap (a daily rule over 50 years)

struct Prop {
    QString name;
    QHash<QString, QString> params;
    QString value;
};

// "DTSTART;TZID=\"Asia/Shanghai\":20270104T100000": the first colon outside quotes ends the parameters
Prop splitProp(const QString &line) {
    Prop p;
    bool quoted = false;
    int colon = -1;
    for (int i = 0; i < line.size(); ++i) {
        if (line[i] == u'"')
            quoted = !quoted;
        else if (line[i] == u':' && !quoted) {
            colon = i;
            break;
        }
    }
    if (colon < 0)
        return p;
    const QStringList head = line.left(colon).split(u';');
    p.name = head.value(0).trimmed().toUpper();
    for (int i = 1; i < head.size(); ++i) {
        const int eq = int(head[i].indexOf(u'='));
        if (eq > 0)
            p.params.insert(head[i].left(eq).trimmed().toUpper(), head[i].mid(eq + 1).remove(u'"'));
    }
    p.value = line.mid(colon + 1);
    return p;
}

QString unescape(const QString &v) {
    QString out;
    out.reserve(v.size());
    for (int i = 0; i < v.size(); ++i) {
        if (v[i] == u'\\' && i + 1 < v.size()) {
            const QChar n = v[++i];
            out += (n == u'n' || n == u'N') ? QChar(u'\n') : n;
        } else {
            out += v[i];
        }
    }
    return out;
}

QTimeZone zoneOf(const QString &tzid) {
    if (tzid.isEmpty())
        return QTimeZone::LocalTime;
    QTimeZone tz(tzid.toUtf8());
    if (!tz.isValid())
        tz = QTimeZone(QTimeZone::windowsIdToDefaultIanaId(tzid.toUtf8()));
    return tz.isValid() ? tz : QTimeZone(QTimeZone::LocalTime);
}

// a DATE or DATE-TIME value; *allDay set for a DATE
QDateTime parseDt(const QString &value, const QHash<QString, QString> &params, bool *allDay = nullptr) {
    const QString v = value.trimmed();
    const bool date = params.value(QStringLiteral("VALUE")).compare(QLatin1String("DATE"), Qt::CaseInsensitive) == 0 || v.size() == 8;
    if (allDay)
        *allDay = date;
    const QDate d = QDate::fromString(v.left(8), QStringLiteral("yyyyMMdd"));
    if (!d.isValid())
        return {};
    if (date)
        return QDateTime(d, QTime(0, 0), QTimeZone::LocalTime);
    const QTime t = QTime::fromString(v.mid(9, 6), QStringLiteral("HHmmss"));
    if (!t.isValid())
        return {};
    if (v.endsWith(u'Z'))
        return QDateTime(d, t, QTimeZone::UTC);
    return QDateTime(d, t, zoneOf(params.value(QStringLiteral("TZID"))));
}

// "P1DT2H", "PT45M", "-PT15M" -> ms
qint64 parseDuration(const QString &v) {
    static const QRegularExpression re(QStringLiteral("^([+-])?P(?:(\\d+)W)?(?:(\\d+)D)?(?:T(?:(\\d+)H)?(?:(\\d+)M)?(?:(\\d+)S)?)?$"));
    const auto m = re.match(v.trimmed());
    if (!m.hasMatch())
        return 0;
    const qint64 ms = ((m.captured(2).toLongLong() * 7 + m.captured(3).toLongLong()) * 86400 + m.captured(4).toLongLong() * 3600 +
                       m.captured(5).toLongLong() * 60 + m.captured(6).toLongLong()) * 1000;
    return m.captured(1) == QLatin1String("-") ? -ms : ms;
}

QStringList unfold(const QByteArray &data) {
    QStringList out;
    for (QString line : QString::fromUtf8(data).split(u'\n')) {
        if (line.endsWith(u'\r'))
            line.chop(1);
        if (!line.isEmpty() && (line[0] == u' ' || line[0] == u'\t') && !out.isEmpty())
            out.last() += line.mid(1);
        else if (!line.isEmpty())
            out.append(line);
    }
    return out;
}

bool overlaps(const Event &e, const QDateTime &from, const QDateTime &to) {
    return e.start < to && (e.end > from || (e.end <= e.start && e.start >= from));
}

QString occKey(const QString &uid, const QDateTime &t) { return uid + u'|' + QString::number(t.toMSecsSinceEpoch()); }

struct Rule {
    QString freq;
    int interval = 1;
    int count = -1;
    QDateTime until; // inclusive
    QList<int> byDay; // 1..7, Monday 1
};

Rule parseRule(const QString &rrule) {
    static const QStringList days = {QStringLiteral("MO"), QStringLiteral("TU"), QStringLiteral("WE"), QStringLiteral("TH"),
                                     QStringLiteral("FR"), QStringLiteral("SA"), QStringLiteral("SU")};
    Rule r;
    for (const QString &part : rrule.split(u';', Qt::SkipEmptyParts)) {
        const QString k = part.section(u'=', 0, 0).toUpper(), v = part.section(u'=', 1);
        if (k == QLatin1String("FREQ"))
            r.freq = v.toUpper();
        else if (k == QLatin1String("INTERVAL"))
            r.interval = qMax(1, v.toInt());
        else if (k == QLatin1String("COUNT"))
            r.count = qMax(0, v.toInt());
        else if (k == QLatin1String("UNTIL")) {
            bool day = false;
            r.until = parseDt(v, {}, &day);
            if (day) // a DATE means the whole day
                r.until = r.until.addDays(1).addMSecs(-1);
        }
        else if (k == QLatin1String("BYDAY"))
            for (const QString &d : v.split(u',', Qt::SkipEmptyParts))
                if (const int i = int(days.indexOf(d.right(2).toUpper())); i >= 0)
                    r.byDay.append(i + 1);
    }
    std::sort(r.byDay.begin(), r.byDay.end());
    return r;
}

// every start of e's rule from DTSTART until `to` (or COUNT / UNTIL), in order
QList<QDateTime> starts(const Event &e, const QDateTime &to) {
    const Rule r = parseRule(e.rrule);
    QList<QDateTime> out;
    if (r.freq.isEmpty())
        return out;
    const auto at = [&](const QDate &d) { return QDateTime(d, e.start.time(), e.start.timeRepresentation()); };
    const QDateTime until = r.until;
    int made = 0;
    const auto push = [&](const QDateTime &t) {
        if (t < e.start)
            return true;
        if ((r.count >= 0 && made >= r.count) || (until.isValid() && t > until) || t >= to)
            return false;
        ++made;
        out.append(t);
        return true;
    };
    const QDate first = e.start.date();
    for (int step = 0; step < kMaxSteps; ++step) {
        if (r.freq == QLatin1String("WEEKLY") && !r.byDay.isEmpty()) {
            const QDate monday = first.addDays(1 - first.dayOfWeek()).addDays(qint64(step) * 7 * r.interval);
            for (const int d : r.byDay)
                if (!push(at(monday.addDays(d - 1))))
                    return out;
            continue;
        }
        QDate d;
        if (r.freq == QLatin1String("DAILY"))
            d = first.addDays(qint64(step) * r.interval);
        else if (r.freq == QLatin1String("WEEKLY"))
            d = first.addDays(qint64(step) * 7 * r.interval);
        else if (r.freq == QLatin1String("MONTHLY"))
            d = first.addMonths(step * r.interval);
        else if (r.freq == QLatin1String("YEARLY"))
            d = first.addYears(step * r.interval);
        else
            return out;
        if (!push(at(d)))
            return out;
    }
    return out;
}

const QStringList &meetingHosts() {
    static const QStringList hosts = {
        QStringLiteral("zoom.us"), QStringLiteral("meet.google.com"), QStringLiteral("teams.microsoft.com"),
        QStringLiteral("teams.live.com"), QStringLiteral("meeting.tencent.com"), QStringLiteral("voovmeeting.com"),
        QStringLiteral("feishu.cn"), QStringLiteral("larksuite.com"), QStringLiteral("webex.com"), QStringLiteral("dingtalk.com")};
    return hosts;
}

QStringList links(const QString &text) {
    static const QRegularExpression re(QStringLiteral("https?://[^\\s<>\"'\\\\)]+"));
    QStringList out;
    for (auto it = re.globalMatch(text); it.hasNext();)
        out.append(it.next().captured(0));
    return out;
}

} // namespace

QList<Event> parse(const QByteArray &data, const QString &source) {
    QList<Event> out;
    Event cur;
    bool inEvent = false;
    int nested = 0; // VALARM and other components inside the event
    qint64 duration = -1;
    for (const QString &line : unfold(data)) {
        const Prop p = splitProp(line);
        if (p.name == QLatin1String("BEGIN")) {
            if (p.value.trimmed().compare(QLatin1String("VEVENT"), Qt::CaseInsensitive) == 0 && !inEvent) {
                cur = Event{};
                cur.source = source;
                inEvent = true;
                nested = 0;
                duration = -1;
            } else if (inEvent) {
                ++nested;
            }
            continue;
        }
        if (p.name == QLatin1String("END")) {
            if (inEvent && nested > 0) {
                --nested;
            } else if (inEvent) {
                inEvent = false;
                if (!cur.start.isValid())
                    continue;
                if (!cur.end.isValid() || cur.end < cur.start)
                    cur.end = duration >= 0 ? cur.start.addMSecs(duration) : cur.allDay ? cur.start.addDays(1) : cur.start;
                out.append(cur);
            }
            continue;
        }
        if (!inEvent || nested > 0)
            continue;
        if (p.name == QLatin1String("UID"))
            cur.uid = p.value.trimmed();
        else if (p.name == QLatin1String("SUMMARY"))
            cur.summary = unescape(p.value).trimmed();
        else if (p.name == QLatin1String("LOCATION"))
            cur.location = unescape(p.value).trimmed();
        else if (p.name == QLatin1String("DESCRIPTION"))
            cur.description = unescape(p.value);
        else if (p.name == QLatin1String("URL"))
            cur.url = p.value.trimmed();
        else if (p.name == QLatin1String("DTSTART"))
            cur.start = parseDt(p.value, p.params, &cur.allDay);
        else if (p.name == QLatin1String("DTEND"))
            cur.end = parseDt(p.value, p.params);
        else if (p.name == QLatin1String("DURATION"))
            duration = qMax<qint64>(0, parseDuration(p.value));
        else if (p.name == QLatin1String("RRULE"))
            cur.rrule = p.value.trimmed();
        else if (p.name == QLatin1String("EXDATE")) {
            for (const QString &v : p.value.split(u',', Qt::SkipEmptyParts))
                if (const QDateTime t = parseDt(v, p.params); t.isValid())
                    cur.exdates.append(t);
        } else if (p.name == QLatin1String("RECURRENCE-ID"))
            cur.recurrenceId = parseDt(p.value, p.params);
        else if (p.name == QLatin1String("STATUS"))
            cur.cancelled = p.value.trimmed().compare(QLatin1String("CANCELLED"), Qt::CaseInsensitive) == 0;
    }
    return out;
}

QList<Event> occurrences(const QList<Event> &events, const QDateTime &from, const QDateTime &to) {
    QSet<QString> overridden; // uid|original start of every override, cancelled ones included
    for (const auto &e : events)
        if (e.recurrenceId.isValid())
            overridden.insert(occKey(e.uid, e.recurrenceId));
    QList<Event> out;
    for (const auto &e : events) {
        if (e.recurrenceId.isValid() || e.rrule.isEmpty()) {
            if (!e.cancelled && overlaps(e, from, to))
                out.append(e);
            continue;
        }
        if (e.cancelled)
            continue;
        QSet<qint64> skip;
        for (const auto &x : e.exdates)
            skip.insert(x.toMSecsSinceEpoch());
        const qint64 length = e.start.msecsTo(e.end);
        for (const QDateTime &s : starts(e, to)) {
            if (skip.contains(s.toMSecsSinceEpoch()) || overridden.contains(occKey(e.uid, s)))
                continue;
            Event o = e;
            o.rrule.clear();
            o.exdates.clear();
            o.start = s;
            o.end = s.addMSecs(length);
            if (overlaps(o, from, to))
                out.append(o);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Event &a, const Event &b) { return a.start < b.start; });
    return out;
}

QList<Event> dedupe(const QList<Event> &events) {
    QList<Event> out;
    QHash<QString, int> seen;
    for (const auto &e : events) {
        const QString t = QString::number(e.start.toMSecsSinceEpoch());
        const QString byUid = e.uid.isEmpty() ? QString() : e.uid + u'|' + t;
        const QString byTitle = e.summary.simplified().toLower() + u'|' + t;
        const int at = !byUid.isEmpty() && seen.contains(byUid) ? seen.value(byUid) : seen.value(byTitle, -1);
        if (at >= 0) {
            Event &kept = out[at];
            if (kept.url.isEmpty())
                kept.url = e.url;
            if (kept.location.isEmpty())
                kept.location = e.location;
            continue;
        }
        if (!byUid.isEmpty())
            seen.insert(byUid, int(out.size()));
        seen.insert(byTitle, int(out.size()));
        out.append(e);
    }
    return out;
}

QString joinLink(const Event &e) {
    if (e.url.startsWith(QLatin1String("https://")) || e.url.startsWith(QLatin1String("http://")))
        return e.url;
    for (const QString &text : {e.location, e.description})
        for (const QString &l : links(text))
            for (const QString &h : meetingHosts())
                if (l.contains(h))
                    return l;
    const QStringList inLocation = links(e.location);
    return inLocation.isEmpty() ? QString() : inLocation.first();
}

QByteArray calendarDataFromMultistatus(const QByteArray &xml) {
    QByteArray out;
    QXmlStreamReader r(xml);
    while (!r.atEnd()) {
        if (r.readNext() == QXmlStreamReader::StartElement && r.name() == QLatin1String("calendar-data"))
            out += r.readElementText().toUtf8() + '\n';
    }
    return out;
}

} // namespace island::ics
