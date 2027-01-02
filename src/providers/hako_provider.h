// hako provider: `hako status --json` at startup, on expand and when ~/.local/state/hako changes; backup now
#pragma once

#include <QFileSystemWatcher>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <optional>

#include "../core/config.h"
#include "../core/provider.h"

namespace island {

struct HakoStatus {
    QString lastAt;     // last_auto.at, else head.date (ISO 8601)
    QString lastResult; // captured, unchanged, skipped, failed, or empty
    QString newestGood; // newest_good.date
    bool paused = false;
    QString pausedReason;
    QString error;
    bool operator==(const HakoStatus &) const = default;
};

std::optional<HakoStatus> parseHakoStatus(const QByteArray &json);

class HakoProvider : public Provider {
    Q_OBJECT
public:
    HakoProvider(const Config &cfg, QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("hako"); }
    QList<Card> cards() const override;
    void activate(const QString &cardId, const QString &actionId) override;
    void setExpanded(bool expanded) override;

private:
    void refresh();
    void statusGone(); // the status read failed: the card leaves
    void rewatch();
    void capture();
    QProcess *run(const QStringList &args);

    QString m_command;
    QString m_stateDir;
    QString m_app;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QPointer<QProcess> m_status;
    QPointer<QProcess> m_capture;
    bool m_again = false;
    std::optional<HakoStatus> m_last;
    QString m_captureError;
    qint64 m_updatedAt = 0;
    qint64 m_quietUntil = 0;
};

} // namespace island
