#include "ui/todo_cli.h"

#include "core/config.h"
#include "providers/agenda_model.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QSaveFile>

#include <cstdio>

namespace island {

namespace {

using namespace agenda;

QString todosFile(const Config &cfg) {
    return expandPath(cfg.string(QStringLiteral("agenda"), QStringLiteral("todos_file"), QStringLiteral("$XDG_CONFIG_HOME/hx-island/todos.json")));
}

QList<Todo> readTodos(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? todosFromJson(f.readAll()) : QList<Todo>();
}

bool writeTodos(const QString &path, const QList<Todo> &todos) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    out.write(todosToJson(todos));
    return out.commit();
}

QString describe(const Todo &t) {
    const QString when = t.repeat == Repeat::Once ? t.date.toString(Qt::ISODate) : t.repeatText();
    return QStringLiteral("%1  %2 %3  %4").arg(t.id, when, t.time.toString(QStringLiteral("HH:mm")), t.title);
}

int fail(const QString &msg) {
    std::fprintf(stderr, "hx-island todo: %s\n", qPrintable(msg));
    return 2;
}

// "add" from flags (--at, --date, --daily, --weekly) or, without --at, from words like the page's field
std::optional<Todo> fromArgs(const QCommandLineParser &p, const QString &text, QString *error) {
    const QDateTime now = QDateTime::currentDateTime();
    if (!p.isSet(QStringLiteral("at"))) {
        const ParsedTodo parsed = parseTodoInput(text, now);
        *error = parsed.error;
        return parsed.todo;
    }
    Todo t;
    t.id = newTodoId();
    t.title = text.simplified();
    t.createdAt = now.toMSecsSinceEpoch();
    t.time = parseTime(p.value(QStringLiteral("at")));
    if (!t.time.isValid()) {
        *error = QStringLiteral("--at wants a time like 15:00");
        return std::nullopt;
    }
    if (t.title.isEmpty()) {
        *error = QStringLiteral("the todo needs a title");
        return std::nullopt;
    }
    if (p.isSet(QStringLiteral("weekly"))) {
        t.repeat = Repeat::Weekly;
        t.weekdays = parseWeekdays(p.value(QStringLiteral("weekly")));
        if (!t.weekdays) {
            *error = QStringLiteral("--weekly wants days like mon,wed,fri");
            return std::nullopt;
        }
    } else if (p.isSet(QStringLiteral("daily"))) {
        t.repeat = Repeat::Daily;
    } else {
        const QString d = p.value(QStringLiteral("date"));
        t.date = d.isEmpty() ? (QDateTime(now.date(), t.time) > now ? now.date() : now.date().addDays(1))
                 : d == QLatin1String("today") ? now.date()
                 : d == QLatin1String("tomorrow") ? now.date().addDays(1)
                                                   : QDate::fromString(d, Qt::ISODate);
        if (!t.date.isValid()) {
            *error = QStringLiteral("--date wants YYYY-MM-DD, today or tomorrow");
            return std::nullopt;
        }
    }
    return t;
}

} // namespace

int runTodoCli(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("hx-island"));
    QCommandLineParser p;
    p.setApplicationDescription(QStringLiteral(
        "Todos on the island (todos.json; the running island picks changes up by itself).\n"
        "  hx-island todo add \"写周报\" --at 15:00 [--date YYYY-MM-DD|today|tomorrow | --daily | --weekly mon,wed,fri]\n"
        "  hx-island todo add \"每周一三五 20:00 健身\"      words, as in the island's field\n"
        "  hx-island todo list | done <id> | rm <id>\n"
        "  hx-island todo import <file.ics>               copy a calendar into the island's calendars folder"));
    p.addHelpOption();
    p.addOption({QStringLiteral("at"), QStringLiteral("time of day, 15:00"), QStringLiteral("time")});
    p.addOption({QStringLiteral("date"), QStringLiteral("the day of a one-off todo"), QStringLiteral("day")});
    p.addOption({QStringLiteral("daily"), QStringLiteral("every day")});
    p.addOption({QStringLiteral("weekly"), QStringLiteral("on these weekdays: mon,wed,fri or 一三五"), QStringLiteral("days")});
    p.addPositionalArgument(QStringLiteral("command"), QStringLiteral("add, list, done, rm or import"));
    QStringList args = app.arguments();
    args.removeAt(1); // "todo"
    p.process(args);
    const QStringList pos = p.positionalArguments();
    const QString cmd = pos.value(0);
    const Config cfg = Config::load();
    const QString file = todosFile(cfg);
    QList<Todo> todos = readTodos(file);

    if (cmd == QLatin1String("list")) {
        for (const Todo &t : std::as_const(todos))
            std::printf("%s%s\n", qPrintable(describe(t)), t.doneFor(QDate::currentDate()) ? "  (done)" : "");
        return 0;
    }
    if (cmd == QLatin1String("add")) {
        QString error;
        const auto t = fromArgs(p, pos.mid(1).join(u' '), &error);
        if (!t)
            return fail(error);
        todos.append(*t);
        if (!writeTodos(file, todos))
            return fail(QStringLiteral("cannot write ") + file);
        std::printf("%s\n", qPrintable(describe(*t)));
        return 0;
    }
    if (cmd == QLatin1String("done") || cmd == QLatin1String("rm")) {
        for (int i = 0; i < todos.size(); ++i) {
            if (todos[i].id != pos.value(1))
                continue;
            if (cmd == QLatin1String("rm"))
                todos.removeAt(i);
            else
                todos[i].doneOn = QDate::currentDate();
            return writeTodos(file, todos) ? 0 : fail(QStringLiteral("cannot write ") + file);
        }
        return fail(QStringLiteral("no todo ") + pos.value(1) + QStringLiteral(" (hx-island todo list)"));
    }
    if (cmd == QLatin1String("import")) {
        const QJsonArray ics = cfg.section(QStringLiteral("agenda")).value(QLatin1String("ics")).toArray();
        const QString dir = expandPath(ics.isEmpty() ? QStringLiteral("$XDG_CONFIG_HOME/hx-island/calendars") : ics.first().toString());
        const QString from = pos.value(1);
        if (!from.endsWith(QLatin1String(".ics")) || !QFileInfo(from).isFile())
            return fail(QStringLiteral("import wants an .ics file"));
        QDir().mkpath(dir);
        const QString to = QDir(dir).filePath(QFileInfo(from).fileName());
        QFile::remove(to);
        if (!QFile::copy(from, to))
            return fail(QStringLiteral("cannot copy to ") + to);
        std::printf("%s\n", qPrintable(to));
        return 0;
    }
    p.showHelp(cmd.isEmpty() ? 0 : 2);
}

} // namespace island
