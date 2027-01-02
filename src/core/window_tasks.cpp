#include "core/window_tasks.h"

#include "core/app_lookup.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <algorithm>

namespace island {

QVariantList windowRows(QList<WindowState> states, qint64 selfPid, const std::function<QString(const WindowState &)> &iconFor) {
    std::stable_sort(states.begin(), states.end(), [](const WindowState &a, const WindowState &b) { return a.seq < b.seq; });
    QVariantList out;
    for (const WindowState &w : std::as_const(states)) {
        if (!w.mapped || (w.flags & (winstate::kSkipTaskbar | winstate::kSkipSwitcher)))
            continue;
        if (selfPid > 0 && w.pid == selfPid)
            continue;
        if (w.title.isEmpty() && w.appId.isEmpty())
            continue;
        QString icon = w.themedIcon;
        if (icon.isEmpty() && iconFor)
            icon = iconFor(w);
        if (icon.isEmpty())
            icon = w.appId;
        out.append(QVariantMap{{QStringLiteral("id"), w.id},
                               {QStringLiteral("title"), w.title},
                               {QStringLiteral("appId"), w.appId},
                               {QStringLiteral("icon"), icon},
                               {QStringLiteral("active"), bool(w.flags & winstate::kActive)},
                               {QStringLiteral("minimized"), bool(w.flags & winstate::kMinimized)}});
    }
    return out;
}

WindowTasks::WindowTasks(QObject *parent) : QObject(parent) {}

WindowTasks *WindowTasks::create(const QString &fixturesDir, QObject *parent) {
    if (qEnvironmentVariable("HX_ISLAND_FAKE_WINDOWS") == QLatin1String("1") || !fixturesDir.isEmpty()) {
        QString file = qEnvironmentVariable("HX_ISLAND_FAKE_WINDOWS_FILE");
        if (file.isEmpty() && !fixturesDir.isEmpty() && QFile::exists(QDir(fixturesDir).filePath(QStringLiteral("windows.json"))))
            file = QDir(fixturesDir).filePath(QStringLiteral("windows.json"));
        return fromFixture(file.isEmpty() ? QStringLiteral(":/hx-island/windows.json") : file, parent);
    }
    return new WindowTasks(parent);
}

WindowTasks *WindowTasks::fromFixture(const QString &file, QObject *parent) {
    auto *t = new WindowTasks(parent);
    t->fake_ = true;
    QFile f(file);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonArray list = QJsonDocument::fromJson(f.readAll()).object().value(QLatin1String("windows")).toArray();
        for (const QJsonValue &v : list) {
            const QJsonObject o = v.toObject();
            WindowState w;
            w.id = o.value(QLatin1String("id")).toString();
            w.title = o.value(QLatin1String("title")).toString();
            w.appId = o.value(QLatin1String("appId")).toString();
            w.themedIcon = o.value(QLatin1String("icon")).toString();
            w.flags = (o.value(QLatin1String("active")).toBool() ? winstate::kActive : 0)
                      | (o.value(QLatin1String("minimized")).toBool() ? winstate::kMinimized : 0)
                      | (o.value(QLatin1String("skipTaskbar")).toBool() ? winstate::kSkipTaskbar : 0);
            w.seq = ++t->seq_;
            t->states_.append(w);
        }
    }
    qInfo("[windows] fixture %s: %d windows", qPrintable(file), int(t->states_.size()));
    t->available_ = true;
    t->publish();
    return t;
}

void WindowTasks::setAvailable(bool on) {
    if (available_ == on)
        return;
    available_ = on;
    emit availableChanged();
}

void WindowTasks::upsert(const WindowState &w) {
    for (WindowState &s : states_)
        if (s.id == w.id) {
            const quint64 seq = s.seq;
            s = w;
            s.seq = seq;
            publish();
            return;
        }
    WindowState n = w;
    n.seq = ++seq_;
    states_.append(n);
    publish();
}

void WindowTasks::remove(const QString &id) {
    const auto n = states_.removeIf([&](const WindowState &s) { return s.id == id; });
    if (n)
        publish();
}

void WindowTasks::activate(const QString &id) {
    if (fake_) { // the fixture: the clicked window comes to the front
        for (WindowState &s : states_)
            s.flags = (s.flags & ~winstate::kActive) | (s.id == id ? winstate::kActive : 0);
        publish();
        return;
    }
    qInfo("[windows] activate %s", qPrintable(id));
    if (activator)
        activator(id);
}

void WindowTasks::publish() {
    const QVariantList rows = windowRows(states_, fake_ ? 0 : QCoreApplication::applicationPid(), [this](const WindowState &w) {
        if (fake_ || w.pid <= 0)
            return QString();
        auto it = iconCache_.constFind(w.pid);
        if (it == iconCache_.cend())
            it = iconCache_.insert(w.pid, appForProcess(w.pid, w.appId).icon);
        return *it;
    });
    if (rows == rows_)
        return;
    rows_ = rows;
    emit windowsChanged();
}

} // namespace island
