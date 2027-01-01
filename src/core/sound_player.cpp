// Sound playback through an external player process, killed on silence
#include "sound_player.h"
#include "provider.h"

#include <QFileInfo>
#include <QStandardPaths>
#include <QTimer>

namespace island {

SoundPlayer::~SoundPlayer() {
    for (const auto &proc : std::as_const(m_procs))
        if (proc && proc->state() != QProcess::NotRunning)
            proc->kill();
}

QStringList SoundPlayer::playerOrder() {
    return {QStringLiteral("paplay"), QStringLiteral("pw-play"), QStringLiteral("aplay"), QStringLiteral("mpv"),
            QStringLiteral("ffplay")};
}

QString SoundPlayer::pickPlayer() {
    for (const auto &name : playerOrder()) {
        const QString path = QStandardPaths::findExecutable(name);
        if (!path.isEmpty())
            return path;
    }
    return {};
}

QStringList SoundPlayer::argsFor(const QString &player, const QString &file) {
    const QString name = QFileInfo(player).fileName();
    if (name == QLatin1String("mpv"))
        return {QStringLiteral("--no-video"), QStringLiteral("--really-quiet"), file};
    if (name == QLatin1String("ffplay"))
        return {QStringLiteral("-nodisp"), QStringLiteral("-autoexit"), QStringLiteral("-loglevel"),
                QStringLiteral("quiet"), file};
    if (name == QLatin1String("aplay"))
        return {QStringLiteral("-q"), file};
    return {file};
}

bool SoundPlayer::play(const QString &key, const QString &file) {
    stop(key);
    if (file.isEmpty() || !QFileInfo::exists(file))
        return false;
    const QString player = pickPlayer();
    if (player.isEmpty())
        return false;
    auto *proc = new QProcess(this);
    proc->setProcessEnvironment(launchEnvironment());
    proc->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    proc->setStandardOutputFile(QProcess::nullDevice());
    connect(proc, &QProcess::finished, proc, &QObject::deleteLater);
    connect(proc, &QProcess::errorOccurred, proc, [proc](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            proc->deleteLater();
    });
    m_procs.insert(key, proc);
    proc->start(player, argsFor(player, file));
    return true;
}

void SoundPlayer::stop(const QString &key) {
    QPointer<QProcess> proc = m_procs.take(key);
    if (!proc || proc->state() == QProcess::NotRunning)
        return;
    proc->terminate();
    // Some backends ignore TERM; finish it without blocking the GUI thread
    QTimer::singleShot(500, proc, [proc] {
        if (proc->state() != QProcess::NotRunning)
            proc->kill();
    });
}

bool SoundPlayer::isPlaying(const QString &key) const {
    const auto proc = m_procs.value(key);
    return proc && proc->state() != QProcess::NotRunning;
}

} // namespace island
