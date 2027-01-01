#include "ui/fixture_hub.h"

#include <QDateTime>
#include <QDir>
#include <QUrl>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>
#include <cmath>

namespace island {

namespace {

const QList<QPair<int, QByteArray>> kRoles = {
    {FixtureHub::IdRole, "id"},           {FixtureHub::ProviderRole, "provider"},
    {FixtureHub::KindRole, "kind"},       {FixtureHub::TitleRole, "title"},
    {FixtureHub::SubtitleRole, "subtitle"}, {FixtureHub::IconRole, "icon"},
    {FixtureHub::ValueRole, "value"},     {FixtureHub::ProgressRole, "progress"},
    {FixtureHub::ActiveRole, "active"},   {FixtureHub::UrgencyRole, "urgency"},
    {FixtureHub::LevelRole, "level"},     {FixtureHub::ActionsRole, "actions"},
    {FixtureHub::OpenAppRole, "openApp"}, {FixtureHub::UpdatedAtRole, "updatedAt"},
    {FixtureHub::PositionMsRole, "positionMs"}, {FixtureHub::DurationMsRole, "durationMs"},
    {FixtureHub::RateRole, "rate"},       {FixtureHub::PositionAtRole, "positionAt"},
    {FixtureHub::InputRole, "input"},     {FixtureHub::RequesterRole, "requester"},
    {FixtureHub::DetailRole, "detail"},
    {FixtureHub::ItemsRole, "items"},
};

QVariant defaultOf(const QByteArray &name) {
    if (name == "progress")
        return -1.0;
    if (name == "active")
        return false;
    if (name == "positionMs" || name == "durationMs")
        return -1;
    if (name == "urgency" || name == "updatedAt" || name == "positionAt")
        return 0;
    if (name == "level")
        return 0.0;
    if (name == "actions" || name == "items")
        return QVariantList();
    if (name == "input" || name == "requester" || name == "detail")
        return QVariantMap();
    return QString();
}

} // namespace

FixtureHub::FixtureHub(QObject *parent) : QAbstractListModel(parent) {
    levelTimer_.setInterval(60);
    connect(&levelTimer_, &QTimer::timeout, this, &FixtureHub::stepLevel);
}

bool FixtureHub::load(const QString &dir) {
    QFile f(dir + QStringLiteral("/cards.json"));
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning("[fixtures] cannot read %s", qPrintable(f.fileName()));
        return false;
    }
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const QJsonValue &v : root.value(QStringLiteral("cards")).toArray()) {
        QJsonObject c = v.toObject();
        // fixtures give ages ("ageSec") so updatedAt is always recent
        c.insert(QStringLiteral("updatedAt"), double(now - c.value(QStringLiteral("ageSec")).toInt() * 1000));
        // "fixture:<file>" icons are files next to cards.json (album art)
        const QString icon = c.value(QStringLiteral("icon")).toString();
        if (icon.startsWith(QLatin1String("fixture:")))
            c.insert(QStringLiteral("icon"), QUrl::fromLocalFile(QDir(dir).absoluteFilePath(icon.mid(8))).toString());
        QJsonObject who = c.value(QStringLiteral("requester")).toObject();
        const QString whoIcon = who.value(QStringLiteral("icon")).toString();
        if (whoIcon.startsWith(QLatin1String("fixture:"))) {
            who.insert(QStringLiteral("icon"), QUrl::fromLocalFile(QDir(dir).absoluteFilePath(whoIcon.mid(8))).toString());
            c.insert(QStringLiteral("requester"), who);
        }
        // a notification banner's picture: "fixture:<file>" in detail.image
        QJsonObject banner = c.value(QStringLiteral("detail")).toObject();
        if (banner.value(QStringLiteral("image")).toString().startsWith(QLatin1String("fixture:"))) {
            banner.insert(QStringLiteral("image"),
                          QUrl::fromLocalFile(QDir(dir).absoluteFilePath(banner.value(QStringLiteral("image")).toString().mid(8))).toString());
            c.insert(QStringLiteral("detail"), banner);
        }
        // notify rows give ages too
        QJsonArray groups = c.value(QStringLiteral("items")).toArray();
        for (auto g = groups.begin(); g != groups.end(); ++g) {
            QJsonObject group = g->toObject();
            // shelf tiles: "fixture:<file>" pictures; clip rows: "ageSec" -> "at"
            QStringList art = group.value(QStringLiteral("art")).toString().split(QLatin1Char('|'));
            if (art.first().startsWith(QLatin1String("fixture:"))) {
                art.first() = QUrl::fromLocalFile(QDir(dir).absoluteFilePath(art.first().mid(8))).toString();
                group.insert(QStringLiteral("art"), art.join(QLatin1Char('|')));
            }
            if (group.contains(QStringLiteral("ageSec")) && !group.contains(QStringLiteral("rows")))
                group.insert(QStringLiteral("at"), double(now - group.value(QStringLiteral("ageSec")).toInt() * 1000));
            QJsonArray rows = group.value(QStringLiteral("rows")).toArray();
            for (auto r = rows.begin(); r != rows.end(); ++r) {
                QJsonObject row = r->toObject();
                row.insert(QStringLiteral("at"), double(now - row.value(QStringLiteral("ageSec")).toInt() * 1000));
                *r = row;
            }
            group.insert(QStringLiteral("rows"), rows);
            *g = group;
        }
        if (!groups.isEmpty())
            c.insert(QStringLiteral("items"), groups);
        // quota items give "ageSec" and windows "resetsInSec", made absolute here
        if (c.value(QStringLiteral("kind")).toString() == QLatin1String("quota")) {
            QJsonArray rows;
            for (const QJsonValue &rv : c.value(QStringLiteral("items")).toArray()) {
                QJsonObject r = rv.toObject();
                if (r.contains(QStringLiteral("ageSec")))
                    r.insert(QStringLiteral("updatedAt"), double(now - r.value(QStringLiteral("ageSec")).toInt() * 1000));
                QJsonArray ws;
                for (const QJsonValue &wv : r.value(QStringLiteral("windows")).toArray()) {
                    QJsonObject w = wv.toObject();
                    if (w.contains(QStringLiteral("resetsInSec")))
                        w.insert(QStringLiteral("resetsAt"), double(now + w.value(QStringLiteral("resetsInSec")).toInt() * 1000));
                    ws.append(w);
                }
                r.insert(QStringLiteral("windows"), ws);
                rows.append(r);
            }
            c.insert(QStringLiteral("items"), rows);
        }
        if (c.contains(QStringLiteral("positionMs")))
            c.insert(QStringLiteral("positionAt"), double(now));
        // weather hours give "inSec" from the start of the hour under way
        QJsonObject detail = c.value(QStringLiteral("detail")).toObject();
        if (detail.value(QStringLiteral("hours")).isArray()) {
            const qint64 hourStart = now - now % (3600 * 1000);
            QJsonArray hours;
            for (const QJsonValue &hv : detail.value(QStringLiteral("hours")).toArray()) {
                QJsonObject h = hv.toObject();
                if (h.contains(QStringLiteral("inSec")))
                    h.insert(QStringLiteral("at"), double(hourStart + h.value(QStringLiteral("inSec")).toInt() * 1000LL));
                hours.append(h);
            }
            detail.insert(QStringLiteral("hours"), hours);
            c.insert(QStringLiteral("detail"), detail);
        }
        all_.append(c);
    }
    if (root.value(QStringLiteral("compact")).isArray()) {
        compact_.clear();
        for (const QJsonValue &k : root.value(QStringLiteral("compact")).toArray())
            compact_.append(k.toString());
        emit compactChanged();
    }
    const QJsonArray scenes = root.value(QStringLiteral("scenes")).toArray();
    for (const QJsonValue &v : scenes) {
        const QJsonObject s = v.toObject();
        const QString name = s.value(QStringLiteral("name")).toString();
        sceneNames_.append(name);
        for (const QJsonValue &id : s.value(QStringLiteral("cards")).toArray())
            sceneIds_[name].append(id.toString());
    }
    setScene(sceneNames_.value(0));
    return true;
}

void FixtureHub::setScene(const QString &name) {
    const int oldCount = count();
    // remove + insert rather than a reset, as islandcore's hub never resets (docs/contract.md)
    if (!rows_.isEmpty()) {
        beginRemoveRows({}, 0, count() - 1);
        rows_.clear();
        endRemoveRows();
    }
    scene_ = name;
    QList<QJsonObject> next;
    const QStringList ids = sceneIds_.value(name);
    for (const QJsonObject &c : std::as_const(all_))
        if (ids.isEmpty() || ids.contains(c.value(QStringLiteral("id")).toString()))
            next.append(c);
    if (!next.isEmpty()) {
        beginInsertRows({}, 0, int(next.size()) - 1);
        rows_ = next;
        sortRows();
        endInsertRows();
    }
    emit sceneChanged();
    emit topChanged();
    emit topLevelChanged();
    if (oldCount != count())
        emit countChanged();
    syncLevelTimer();
}

void FixtureHub::sortRows() {
    std::stable_sort(rows_.begin(), rows_.end(), [](const QJsonObject &a, const QJsonObject &b) {
        const int ua = a.value(QStringLiteral("urgency")).toInt(), ub = b.value(QStringLiteral("urgency")).toInt();
        if (ua != ub)
            return ua > ub;
        return a.value(QStringLiteral("updatedAt")).toDouble() > b.value(QStringLiteral("updatedAt")).toDouble();
    });
}

int FixtureHub::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : int(rows_.size());
}

QVariant FixtureHub::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= rows_.size())
        return {};
    for (const auto &[r, name] : kRoles) {
        if (r != role)
            continue;
        const QJsonValue v = rows_.at(index.row()).value(QString::fromLatin1(name));
        return v.isUndefined() ? defaultOf(name) : v.toVariant();
    }
    return {};
}

QHash<int, QByteArray> FixtureHub::roleNames() const {
    QHash<int, QByteArray> h;
    for (const auto &[r, name] : kRoles)
        h.insert(r, name);
    return h;
}

QVariantMap FixtureHub::rowMap(int row) const {
    QVariantMap m;
    for (const auto &[r, name] : kRoles)
        m.insert(QString::fromLatin1(name), data(index(row), r));
    return m;
}

double FixtureHub::topLevel() const {
    return rows_.isEmpty() ? 0.0 : rows_.first().value(QStringLiteral("level")).toDouble();
}

QVariantMap FixtureHub::top() const {
    return rows_.isEmpty() ? QVariantMap() : rowMap(0);
}

void FixtureHub::answer(const QString &id, const QString &text) {
    qInfo("[fixtures] answer %s (%d chars)", qPrintable(id), int(text.size()));
}

void FixtureHub::activate(const QString &id, const QString &action) {
    qInfo("[fixtures] activate %s %s", qPrintable(id), qPrintable(action));
    if (action.startsWith(QLatin1String("settings:"))) {
        emit settingsRequested(action.mid(9));
        return;
    }
    for (int i = 0; i < rows_.size(); ++i) {
        if (rows_[i].value(QStringLiteral("id")).toString() != id)
            continue;
        if (action == QLatin1String("play-pause") || action == QLatin1String("toggle")) {
            rows_[i].insert(QStringLiteral("active"), !rows_[i].value(QStringLiteral("active")).toBool());
            emit dataChanged(index(i), index(i), {ActiveRole});
            if (i == 0)
                emit topChanged();
        }
    }
}

void FixtureHub::openApp(const QString &id) {
    qInfo("[fixtures] open app of %s", qPrintable(id));
}

void FixtureHub::setExpanded(bool expanded) {
    qInfo("[fixtures] expanded=%d (providers subscribe only while expanded)", expanded);
}

void FixtureHub::fireInterrupt() {
    for (int i = 0; i < rows_.size(); ++i)
        if (rows_[i].value(QStringLiteral("urgency")).toInt() >= 3) {
            emit interrupt(rowMap(i));
            return;
        }
}

void FixtureHub::syncLevelTimer() {
    bool voice = false;
    for (const QJsonObject &c : std::as_const(rows_))
        voice = voice || c.value(QStringLiteral("provider")).toString() == QLatin1String("voice");
    if (liveLevel_ && voice)
        levelTimer_.start();
    else
        levelTimer_.stop();
}

void FixtureHub::stepLevel() {
    ++levelStep_;
    for (int i = 0; i < rows_.size(); ++i) {
        if (rows_[i].value(QStringLiteral("provider")).toString() != QLatin1String("voice"))
            continue;
        const double l = 0.35 + 0.3 * std::sin(levelStep_ * 0.45) + 0.25 * std::sin(levelStep_ * 1.7);
        rows_[i].insert(QStringLiteral("level"), std::clamp(l, 0.0, 1.0));
        emit dataChanged(index(i), index(i), {LevelRole});
        if (i == 0)
            emit topLevelChanged();
    }
}

} // namespace island
