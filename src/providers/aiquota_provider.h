// aiquota provider: one stat card `aiquota/all` (kind quota) with each AI service's usage windows and reset times.
// Claude Code: the statusLine input a statusline script persists (rate_limits.five_hour / seven_day).
// Codex: the newest rollout jsonl under ~/.codex/sessions (token_count rate_limits). Both read from files only,
// woken by QFileSystemWatcher; idle has no periodic timer, only one single-shot at the next reset.
// DeepSeek: GET /user/balance with a key read from a configured file, once per expand (at most every 60 s).
#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QTimer>

#include "../core/config.h"
#include "../core/provider.h"
#include "aiquota_parse.h"

class QNetworkReply;

namespace island {

class AiQuotaProvider : public Provider {
    Q_OBJECT
public:
    AiQuotaProvider(const Config &cfg, QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("aiquota"); }
    QList<Card> cards() const override;
    void activate(const QString &, const QString &) override {}
    void setExpanded(bool expanded) override;

    // what the card is built from, for tests
    QList<QuotaSource> sources() const;
    QStringList watchedPaths() const;
    // re-read every file now (the watcher's debounce calls it)
    void reload();

private:
    struct CodexFile {
        qint64 size = -1;
        qint64 mtime = 0;
        CodexLimits limits;
    };
    QuotaSource readClaude();
    QuotaSource readCodex();
    void rewatch(const QStringList &paths);
    void armClock();
    void fetchBalance();

    QStringList m_claudeFiles;
    QString m_claudeDir;
    QString m_codexDir;
    int m_alertPct = 80;
    int m_soonMin = 30;
    QString m_deepseekKeyFile;
    QString m_deepseekUrl;

    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QTimer m_clock;
    QHash<QString, CodexFile> m_codexCache;
    QStringList m_codexWatch; // readCodex fills it, reload() watches it
    QuotaSource m_claude;
    QuotaSource m_codex;
    QuotaSource m_deepseek;
    QNetworkAccessManager *m_nam = nullptr;
    QPointer<QNetworkReply> m_reply;
    qint64 m_lastFetch = 0;
};

} // namespace island
