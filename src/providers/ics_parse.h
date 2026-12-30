// iCalendar (RFC 5545) reading for the agenda: VEVENTs out of .ics files and CalDAV calendar-data, their
// occurrences in a range (RRULE DAILY / WEEKLY / MONTHLY / YEARLY with INTERVAL, COUNT, UNTIL, BYDAY; EXDATE;
// RECURRENCE-ID overrides; CANCELLED dropped), one event per meeting across sources, and its join link
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>

namespace island::ics {

struct Event {
    QString uid;
    QString summary;
    QString location;
    QString description;
    QString url;
    QDateTime start; // in the event's own zone (TZID, UTC or local)
    QDateTime end;
    bool allDay = false;
    bool cancelled = false;
    QString rrule;               // raw RRULE value, empty when the event does not repeat
    QList<QDateTime> exdates;
    QDateTime recurrenceId;      // set on an override of one occurrence
    QString source;              // the file or calendar it came from

    bool operator==(const Event &) const = default;
};

// Every VEVENT in data; broken lines and events without DTSTART are skipped
QList<Event> parse(const QByteArray &data, const QString &source = {});
// The occurrences that overlap [from, to), sorted by start; each is a plain (non-repeating) event
QList<Event> occurrences(const QList<Event> &events, const QDateTime &from, const QDateTime &to);
// The same meeting from two calendars (same UID and start, or same title and start) counts once
QList<Event> dedupe(const QList<Event> &events);
// URL, else the first meeting link (Zoom, Meet, Teams, 腾讯会议, 飞书, Webex, 钉钉) in LOCATION or DESCRIPTION,
// else any https link in LOCATION; empty when none. Only http(s)
QString joinLink(const Event &e);

// CalDAV REPORT reply (207 multistatus): the calendar-data of every response, concatenated
QByteArray calendarDataFromMultistatus(const QByteArray &xml);

} // namespace island::ics
