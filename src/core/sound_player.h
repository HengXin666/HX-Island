// Plays one sound file with the first player found (paplay, pw-play, aplay, mpv, ffplay) and can kill it
#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>

namespace island {

class SoundPlayer : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    ~SoundPlayer() override;

    // Same order as HX-webx reminders.ts: friendliest to the desktop first, raw ALSA later
    static QStringList playerOrder();
    // Absolute path of the first installed player, empty when none
    static QString pickPlayer();
    static QStringList argsFor(const QString &player, const QString &file);

    // Starts file under key; a second play under the same key stops the first
    bool play(const QString &key, const QString &file);
    void stop(const QString &key);
    bool isPlaying(const QString &key) const;

private:
    QHash<QString, QPointer<QProcess>> m_procs;
};

} // namespace island
