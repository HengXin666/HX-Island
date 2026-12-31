#include "state_json.h"

#include <QFile>

#include "update/state_file.h"

namespace island {

namespace {

hxui::update::StateFile stateFile(const QString &path, int version, const QStringList &keys) {
    return hxui::update::StateFile(path, version, keys, QStringLiteral("version"));
}

} // namespace

StateRead readState(const QString &path, int version, const QStringList &keys, const char *who) {
    auto f = stateFile(path, version, keys);
    const auto l = f.load();
    StateRead r;
    r.missing = l.status == hxui::update::StateFile::Status::Missing;
    r.newer = l.status == hxui::update::StateFile::Status::Newer;
    if (r.newer)
        qWarning("[%s] %s has version %d, newer than this build's %d: read-only until that build is back", who,
                 qPrintable(path), l.version, version);
    r.data = l.data;
    r.data.remove(QStringLiteral("version"));
    return r;
}

bool writeState(const QString &path, int version, const QStringList &keys, QJsonObject data, const char *who) {
    auto f = stateFile(path, version, keys);
    f.load();
    if (!f.save(std::move(data))) {
        qWarning("[%s] %s", who, qPrintable(f.error()));
        return false;
    }
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return true;
}

} // namespace island
