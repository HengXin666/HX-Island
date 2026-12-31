// The island's own JSON state files ({"version": N, ...}) through HX-UI-Qt's StateFile: a file of a newer version is
// read but never written, an unreadable one is moved to <path>.corrupt-<time>, top-level keys this build does not
// know are written back
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace island {

struct StateRead {
    QJsonObject data;     // empty when missing or unreadable
    bool missing = false; // no file yet
    bool newer = false;   // written by a newer build: show it, write nothing
};

// keys: the top-level keys this build writes; who names the log tag, e.g. "clip"
StateRead readState(const QString &path, int version, const QStringList &keys, const char *who);
// Reads the file again first, so keys a newer build of the same version added survive; refuses (false, logged) when
// the file on disk is newer or the write failed. The file is owner-only: it holds the user's own texts
bool writeState(const QString &path, int version, const QStringList &keys, QJsonObject data, const char *who);

} // namespace island
