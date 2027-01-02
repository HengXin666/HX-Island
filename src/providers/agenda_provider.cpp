// agenda provider: files in and out, turning todos, meetings, focus and water into reminders, the page's actions
#include "agenda_provider.h"
#include "../core/icons.h"
#include "../core/state_json.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

#include "../core/provider.h"
#include <QSaveFile>

#include "caldav_client.h"

namespace island {

using namespace agenda;

namespace {

constexpr int kHorizonHours = 36; // meetings armed this far ahead; the midnight turn re-arms the next day's
const QString kTodo = QStringLiteral("todo:");
const QString kEvent = QStringLiteral("event:");
const QString kFocus = QStringLiteral("focus:");
const QString kWater = QStringLiteral("water");
const QString kSit = QStringLiteral("sit");
// agenda.json: the focus session, the day's water and when 久坐 last rang, {"version": kStateVersion, ...}
constexpr int kStateVersion = 1;
const QStringList kStateKeys{QStringLiteral("focus"), QStringLiteral("water"), QStringLiteral("waterRangAt"),
                             QStringLiteral("sitRangAt")};

QByteArray readAll(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

bool writeAll(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    out.write(data);
    return out.commit();
}

int minutesOf(const QString &hhmm, int fallback) {
    const QTime t = agenda::parseTime(hhmm);
    return t.isValid() ? t.hour() * 60 + t.minute() : fallback;
}

} // namespace

AgendaProvider::AgendaProvider(const Config &cfg, QObject *parent, Clock clock)
    : Provider(parent), m_clock(clock ? std::move(clock) : Clock(&nowMs)), m_engine(QStringLiteral("agenda/remind/"), this),
      m_open([](const QString &url) { startDetachedClean(QStringLiteral("xdg-open"), {url}); }) {
    const QString me = id();
    m_todosFile = expandPath(cfg.string(me, QStringLiteral("todos_file"), QStringLiteral("$XDG_CONFIG_HOME/hx-island/todos.json")));
    m_stateFile = expandPath(cfg.string(me, QStringLiteral("state_file"), QStringLiteral("$XDG_STATE_HOME/hx-island/agenda.json")));
    m_caldavCache = QFileInfo(m_stateFile).absolutePath() + QStringLiteral("/caldav-cache.ics");
    for (const auto &v : cfg.section(me).value(QLatin1String("ics")).toArray())
        m_icsPaths.append(expandPath(v.toString()));
    m_sound = cfg.string(me, QStringLiteral("sound"), QStringLiteral("/usr/share/sounds/freedesktop/stereo/complete.oga"));
    m_leadMin = qBound(0, cfg.integer(me, QStringLiteral("meeting_lead_min"), 5), 120);
    m_focus.workMin = qBound(1, cfg.integer(me, QStringLiteral("focus_work_min"), 25), 240);
    m_focus.breakMin = qBound(1, cfg.integer(me, QStringLiteral("focus_break_min"), 5), 120);
    m_water.enabled = cfg.boolean(me, QStringLiteral("water_enabled"), false);
    m_water.goal = qBound(1, cfg.integer(me, QStringLiteral("water_goal"), 8), 40);
    m_water.intervalMin = qBound(1, cfg.integer(me, QStringLiteral("water_interval_min"), 40), 600);
    m_water.fromMin = minutesOf(cfg.string(me, QStringLiteral("water_from"), QStringLiteral("09:00")), 9 * 60);
    m_water.toMin = minutesOf(cfg.string(me, QStringLiteral("water_to"), QStringLiteral("22:00")), 22 * 60);
    // settings 专注与健康: 久坐提醒 (off by default: it never rang before #119 wired it) and 午休不提醒, which, like the
    // 提醒时段 above, holds for both water and 久坐
    m_sitEnabled = cfg.boolean(me, QStringLiteral("sit_enabled"), false);
    m_sitMin = qBound(5, cfg.integer(me, QStringLiteral("sit_min"), 60), 600);
    if (cfg.boolean(me, QStringLiteral("nap_quiet"), true)) {
        m_napFrom = qBound(0, cfg.integer(me, QStringLiteral("nap_from"), 12 * 60), 1439);
        m_napTo = qBound(0, cfg.integer(me, QStringLiteral("nap_to"), 13 * 60 + 30), 1439);
    }
    m_startedAt = now();

    m_engine.setClock(m_clock);
    m_engine.setOpener([this](const QString &url) { m_open(url); });
    m_engine.setSoundForSource(QStringLiteral("agenda"), true);
    connect(&m_engine, &ReminderEngine::cardsChanged, this, &Provider::cardsChanged);
    connect(&m_engine, &ReminderEngine::fired, this, &AgendaProvider::onFired);
    connect(&m_engine, &ReminderEngine::finished, this, &AgendaProvider::onFinished);

    for (QTimer *t : {&m_reload, &m_ring, &m_midnight})
        t->setSingleShot(true);
    m_reload.setInterval(250);
    connect(&m_reload, &QTimer::timeout, this, &AgendaProvider::reload);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_reload, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_reload, qOverload<>(&QTimer::start));
    connect(&m_ring, &QTimer::timeout, this, [this] {
        emit cardsChanged();
        armRing();
    });
    connect(&m_midnight, &QTimer::timeout, this, [this] {
        rearm();
        emit cardsChanged();
        armMidnight();
    });

    const QString caldavUrl = cfg.string(me, QStringLiteral("caldav_url"));
    if (!caldavUrl.isEmpty()) {
        const QString creds = expandPath(cfg.string(me, QStringLiteral("caldav_credentials_file"),
                                                    QStringLiteral("$XDG_CONFIG_HOME/hx-island/caldav-credentials")));
        const int gapMin = qMax(15, cfg.integer(me, QStringLiteral("caldav_min_gap_min"), 15));
        m_caldav = new CaldavClient(QUrl(caldavUrl), creds, gapMin * 60'000, this);
        m_caldav->setClock(m_clock);
        connect(m_caldav, &CaldavClient::ready, this, [this](const QByteArray &data) {
            m_caldavEvents = ics::parse(data, QStringLiteral("caldav"));
            m_caldavError.clear();
            writeAll(m_caldavCache, data);
            rearm();
            emit cardsChanged();
        });
        connect(m_caldav, &CaldavClient::failed, this, [this](const QString &error) {
            m_caldavError = error;
            emit cardsChanged();
        });
        // the last answer stands in until the island opens and asks again
        m_caldavEvents = ics::parse(readAll(m_caldavCache), QStringLiteral("caldav"));
    }

    readState();
    readTodos();
    readCalendars();
    watch();
    rearm();
    armRing();
    armMidnight();
}

void AgendaProvider::setOpener(ReminderEngine::Opener open) { m_open = std::move(open); }

void AgendaProvider::reload() {
    readTodos();
    readCalendars();
    watch();
    rearm();
    emit cardsChanged();
}

void AgendaProvider::readTodos() {
    m_todos = todosFromJson(island::readState(m_todosFile, kTodosVersion, kTodosKeys, "agenda").data);
}

// read, change, write back: the CLI may have written since the last read
void AgendaProvider::changeTodos(const std::function<void(QList<Todo> &)> &change) {
    readTodos();
    change(m_todos);
    island::writeState(m_todosFile, kTodosVersion, kTodosKeys, todosToJson(m_todos), "agenda");
}

void AgendaProvider::readCalendars() {
    m_fileEvents.clear();
    for (const QString &path : std::as_const(m_icsPaths)) {
        const QFileInfo info(path);
        QStringList files;
        if (info.isDir())
            for (const QFileInfo &f : QDir(path).entryInfoList({QStringLiteral("*.ics")}, QDir::Files, QDir::Name))
                files.append(f.absoluteFilePath());
        else if (info.isFile())
            files.append(path);
        for (const QString &f : files)
            m_fileEvents += ics::parse(readAll(f), QFileInfo(f).fileName());
    }
}

void AgendaProvider::readState() {
    const QJsonObject o = island::readState(m_stateFile, kStateVersion, kStateKeys, "agenda").data;
    m_focus = Focus::fromJson(o.value(QLatin1String("focus")).toObject(), m_focus.workMin, m_focus.breakMin);
    m_water.readState(o.value(QLatin1String("water")).toObject());
    m_waterRangAt = o.value(QLatin1String("waterRangAt")).toInteger(-1);
    m_sitRangAt = o.value(QLatin1String("sitRangAt")).toInteger(-1);
}

void AgendaProvider::writeState() const {
    const QJsonObject o{{QStringLiteral("focus"), m_focus.toJson()},
                        {QStringLiteral("water"), m_water.stateJson()},
                        {QStringLiteral("waterRangAt"), m_waterRangAt},
                        {QStringLiteral("sitRangAt"), m_sitRangAt}};
    island::writeState(m_stateFile, kStateVersion, kStateKeys, o, "agenda");
}

// the todos' folder (QSaveFile replaces the file, which drops a file watch) and every calendar file and folder
void AgendaProvider::watch() {
    QStringList paths{QFileInfo(m_todosFile).absolutePath()};
    QDir().mkpath(paths.first());
    if (QFileInfo::exists(m_todosFile))
        paths.append(m_todosFile);
    for (const QString &p : std::as_const(m_icsPaths)) {
        const QFileInfo info(p);
        if (info.isDir()) {
            paths.append(p);
            for (const QFileInfo &f : QDir(p).entryInfoList({QStringLiteral("*.ics")}, QDir::Files))
                paths.append(f.absoluteFilePath());
        } else if (info.exists()) {
            paths.append(p);
        }
    }
    const QStringList had = m_watcher.files() + m_watcher.directories();
    QStringList add;
    for (const QString &p : std::as_const(paths))
        if (!had.contains(p))
            add.append(p);
    if (!add.isEmpty())
        m_watcher.addPaths(add);
}

QList<ics::Event> AgendaProvider::events(const QDateTime &from, const QDateTime &to) const {
    return ics::dedupe(ics::occurrences(m_fileEvents + m_caldavEvents, from, to));
}

QString AgendaProvider::eventKey(const ics::Event &e) {
    const QByteArray key = (e.uid.isEmpty() ? e.summary : e.uid).toUtf8() + '|' + QByteArray::number(e.start.toMSecsSinceEpoch());
    return QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex().left(12));
}

Reminder AgendaProvider::base(const QString &rid) const {
    Reminder r;
    r.id = rid;
    r.source = QStringLiteral("agenda");
    r.deliver = QStringLiteral("island");
    r.soundFile = m_sound;
    r.createdAt = m_startedAt;
    return r;
}

void AgendaProvider::rearm() {
    m_rearmQueued = false;
    const QDateTime n = nowDt();
    QList<Reminder> list;
    for (const Todo &t : std::as_const(m_todos)) {
        const auto when = t.nextRing(n);
        if (!when)
            continue;
        Reminder r = base(kTodo + t.id);
        r.title = t.title;
        r.label = t.repeat == Repeat::Once ? QStringLiteral("待办") : QStringLiteral("待办 · ") + t.repeatText();
        r.body = hhmm(*when);
        r.icon = icon::todo;
        r.at = when->toMSecsSinceEpoch();
        r.lastFiredAt = t.firedAt;
        r.doneLabel = QStringLiteral("完成");
        list.append(r);
    }
    for (const ics::Event &e : events(n, n.addSecs(kHorizonHours * 3600))) {
        if (e.allDay || e.start <= n)
            continue;
        const QDateTime start = e.start.toLocalTime();
        Reminder r = base(kEvent + eventKey(e));
        r.title = e.summary.isEmpty() ? QStringLiteral("会议") : e.summary;
        r.label = QStringLiteral("会议 ") + hhmm(start);
        QStringList body{hhmm(start) + QStringLiteral(" – ") + hhmm(e.end.toLocalTime())};
        if (!e.location.isEmpty() && !e.location.contains(QLatin1String("://")))
            body.append(e.location);
        r.body = body.join(QStringLiteral(" · "));
        r.icon = icon::agenda;
        r.url = ics::joinLink(e);
        r.at = start.toMSecsSinceEpoch() - qint64(m_leadMin) * 60'000;
        r.snoozable = false;
        list.append(r);
    }
    if (m_focus.running()) {
        const bool work = m_focus.phase == Focus::Phase::Work;
        Reminder r = base(kFocus + QString::number(m_focus.startedAt));
        r.title = work ? QStringLiteral("专注完成") : QStringLiteral("休息结束");
        r.body = work ? QStringLiteral("休息 %1 分钟, 起来走走").arg(m_focus.breakMin) : QStringLiteral("再来一轮, 或者先忙别的");
        r.label = work ? QStringLiteral("专注") : QStringLiteral("休息");
        r.icon = icon::focus;
        r.at = m_focus.endsAt;
        r.doneLabel = QStringLiteral("好");
        r.snoozable = false;
        list.append(r);
    }
    if (m_water.enabled) {
        const QDate today = n.date();
        Reminder r = base(kWater);
        r.title = QStringLiteral("该喝水啦～");
        r.body = QStringLiteral("今天 %1/%2 杯").arg(m_water.count(today)).arg(m_water.goal);
        r.label = QStringLiteral("饮水");
        r.doneLabel = QStringLiteral("喝了");
        r.intervalMinutes = m_water.intervalMin;
        r.windowFrom = m_water.fromMin;
        r.windowTo = m_water.toMin;
        // an interval after the last ring and after the last cup (an undone cup moves it back); goal met: tomorrow
        r.lastFiredAt = m_waterRangAt;
        const qint64 cup = m_water.lastCup(today);
        r.notBefore = cup >= 0 ? cup + qint64(m_water.intervalMin) * 60'000 : 0;
        if (m_water.count(today) >= m_water.goal)
            r.notBefore = QDateTime(today.addDays(1), QTime(m_water.fromMin / 60, m_water.fromMin % 60)).toMSecsSinceEpoch();
        r.quietFrom = m_napFrom;
        r.quietTo = m_napTo;
        // a focus block in progress is not interrupted: after it ends
        if (m_focus.running() && m_focus.phase == Focus::Phase::Work)
            r.notBefore = qMax(r.notBefore, m_focus.endsAt);
        list.append(r);
    }
    if (m_sitEnabled) { // 久坐提醒: every sit_min inside the water's 提醒时段, counted again from each ring
        Reminder r = base(kSit);
        r.title = QStringLiteral("起来活动一下");
        r.body = QStringLiteral("已经坐了 %1 分钟").arg(m_sitMin);
        r.label = QStringLiteral("久坐");
        r.doneLabel = QStringLiteral("起身了");
        r.intervalMinutes = m_sitMin;
        r.windowFrom = m_water.fromMin;
        r.windowTo = m_water.toMin;
        r.quietFrom = m_napFrom;
        r.quietTo = m_napTo;
        r.lastFiredAt = m_sitRangAt;
        if (m_focus.running() && m_focus.phase == Focus::Phase::Work)
            r.notBefore = m_focus.endsAt;
        list.append(r);
    }
    // a card already up, or snoozed, stays until it is answered, even when what made it is gone (a once todo that
    // rang, a deleted todo, a past meeting)
    QSet<QString> ids;
    for (const auto &r : std::as_const(list))
        ids.insert(r.id);
    const ReminderScheduler &s = m_engine.scheduler();
    for (const auto &r : s.reminders())
        if (!ids.contains(r.id) && (s.isOpen(r.id) || s.isSnoozed(r.id)))
            list.append(r);
    m_engine.setReminders(list);
}

// the engine's signals arrive from inside its tick(): re-arm once it has returned
void AgendaProvider::rearmLater() {
    if (m_rearmQueued)
        return;
    m_rearmQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        if (m_rearmQueued)
            rearm();
        emit cardsChanged();
    }, Qt::QueuedConnection);
}

void AgendaProvider::armRing() {
    if (!m_focus.running()) {
        m_ring.stop();
        return;
    }
    // the ring moves 1/120 of the phase per step (12.5 s for 25 min), no faster than 5 s
    const qint64 left = m_focus.endsAt - now();
    if (left <= 0) {
        m_ring.stop();
        return;
    }
    const qint64 step = qBound(qint64(5000), (m_focus.endsAt - m_focus.startedAt) / 120, qint64(60'000));
    m_ring.start(int(qMin(step, left)));
}

void AgendaProvider::armMidnight() {
    const QDateTime n = nowDt();
    const qint64 next = QDateTime(n.date().addDays(1), QTime(0, 0, 2)).toMSecsSinceEpoch();
    m_midnight.start(int(qBound(qint64(1000), next - n.toMSecsSinceEpoch(), qint64(26) * 3600'000)));
}

void AgendaProvider::onFired(const Reminder &r) {
    if (r.id.startsWith(kTodo)) {
        const QString tid = r.id.mid(kTodo.size());
        changeTodos([&](QList<Todo> &list) {
            for (Todo &t : list)
                if (t.id == tid)
                    t.firedAt = r.lastFiredAt;
        });
    } else if (r.id.startsWith(kFocus)) {
        if (m_focus.running() && r.id == kFocus + QString::number(m_focus.startedAt))
            m_focus.advance(r.lastFiredAt);
        writeState();
        armRing();
    } else if (r.id == kWater) {
        m_waterRangAt = r.lastFiredAt;
        writeState();
    } else if (r.id == kSit) {
        m_sitRangAt = r.lastFiredAt;
        writeState();
    }
    rearmLater();
}

void AgendaProvider::onFinished(const Reminder &r, const QString &actionId) {
    if (actionId != QLatin1String("done"))
        return;
    if (r.id.startsWith(kTodo)) {
        const QString tid = r.id.mid(kTodo.size());
        const QDate today = nowDt().date();
        changeTodos([&](QList<Todo> &list) {
            for (Todo &t : list)
                if (t.id == tid)
                    t.doneOn = t.repeat == Repeat::Once ? today : QDateTime::fromMSecsSinceEpoch(r.lastFiredAt).date();
        });
    } else if (r.id == kWater) {
        m_water.drink(now());
        writeState();
    }
    rearmLater();
}

void AgendaProvider::activate(const QString &cardId, const QString &actionId) {
    if (m_engine.activate(cardId, actionId))
        return;
    if (cardId != QLatin1String(kTodayId) && cardId != QLatin1String(kFocusId))
        return;
    if (pageAction(actionId)) {
        rearm();
        emit cardsChanged();
    }
}

// the page's own actions; returns whether anything changed
bool AgendaProvider::pageAction(const QString &a) {
    const QDate today = nowDt().date();
    if (a == QLatin1String("focus-start") || a == QLatin1String("focus-break")) {
        a == QLatin1String("focus-start") ? m_focus.startWork(now()) : m_focus.startBreak(now());
        writeState();
        armRing();
        return true;
    }
    if (a == QLatin1String("focus-stop")) {
        m_focus.stop();
        writeState();
        armRing();
        return true;
    }
    if (a == QLatin1String("water-drink") || a == QLatin1String("water-undo") || a == QLatin1String("water-toggle")) {
        if (a == QLatin1String("water-drink"))
            m_water.drink(now());
        else if (a == QLatin1String("water-undo") && !m_water.undo(today))
            return false;
        else if (a == QLatin1String("water-toggle"))
            m_water.enabled = !m_water.enabled;
        writeState();
        return true;
    }
    const QString arg = a.section(u':', 1);
    if (a.startsWith(QLatin1String("done:")) || a.startsWith(QLatin1String("delete:"))) {
        const bool remove = a.startsWith(QLatin1String("delete:"));
        changeTodos([&](QList<Todo> &list) {
            for (int i = 0; i < list.size(); ++i) {
                if (list[i].id != arg)
                    continue;
                if (remove)
                    list.removeAt(i);
                else
                    list[i].doneOn = list[i].doneFor(today) ? QDate() : today;
                return;
            }
        });
        return true;
    }
    if (a.startsWith(QLatin1String("join:"))) {
        const QDateTime n = nowDt();
        for (const auto &e : events(QDateTime(today, QTime(0, 0)), n.addSecs(kHorizonHours * 3600)))
            if (eventKey(e) == arg && !ics::joinLink(e).isEmpty())
                m_open(ics::joinLink(e));
        return false;
    }
    return false;
}

void AgendaProvider::answer(const QString &cardId, const QString &text) {
    if (cardId != QLatin1String(kTodayId))
        return;
    const ParsedTodo p = parseTodoInput(text, nowDt());
    if (p.todo)
        changeTodos([&](QList<Todo> &list) { list.append(*p.todo); });
    m_fieldError = p.error;
    rearm();
    emit cardsChanged();
}

void AgendaProvider::setExpanded(bool expanded) {
    if (!expanded)
        return;
    emit cardsChanged(); // the timeline's now / next as of this opening
    if (m_caldav)
        m_caldav->fetchIfStale();
}

QList<Card> AgendaProvider::cards() const {
    QList<Card> out{todayCard()};
    if (m_focus.running())
        out.append(focusCard());
    out += m_engine.cards();
    return out;
}

} // namespace island
