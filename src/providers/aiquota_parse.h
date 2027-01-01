// AI quota: the local files Claude Code and Codex leave behind, parsed into usage windows (aiquota_provider.h).
// Read only; no login token is read and no vendor quota API is called
#pragma once

#include <QByteArray>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QtGlobal>
#include <optional>

namespace island {

struct QuotaWindow {
    QString label;       // 5 小时, 每周
    int minutes = 0;     // window length, 0 unknown
    double used = -1.0;  // 0..1, -1 unknown
    qint64 resetsAt = 0; // ms since epoch, 0 unknown
    bool reset = false;  // the record's window has already reset: used is 0 until the tool reports again

    bool operator==(const QuotaWindow &) const = default;
};

struct QuotaSource {
    QString id;   // claude, codex, deepseek
    QString name; // Claude Code, Codex, DeepSeek
    QList<QuotaWindow> windows;
    QString plan;      // plus, pro, ...
    QString model;     // the model the record was made with (Claude Code's statusline), empty when unknown
    QString balance;   // API balance (DeepSeek): "¥110.00"
    QString note;      // why there are no numbers, or what they mean
    qint64 updatedAt = 0; // ms: when the tool wrote the record
    bool alert = false;   // balance unusable (DeepSeek is_available false), account refused (magpie)
    // where a local source came from (aiquota_local.h): 喜鹊 / CC Switch / Claude Code 设置 / Codex 设置, empty for
    // the official records
    QString origin;
    QString account; // the account, masked ("hx…6@gmail.com")
    QString brand;   // a bundled logo key (assets/ai-icons/<brand>.png), empty when none fits
    QString icon;    // a logo QML can load (file:// of magpie's icon, image://appicon/magpie), empty when none
    QString status;  // why the numbers may be old or missing: "中转站无法访问 (HTTP 502)", "喜鹊未运行 · 缓存"

    bool operator==(const QuotaSource &) const = default;
    bool hasData() const { return !windows.isEmpty() || !balance.isEmpty(); }
    QVariantMap toVariantMap() const;
};

// "5 小时" for 300, "每周" for 10080, "N 小时" / "N 天" otherwise
QString windowLabel(int minutes);
// used_percent 0..100 -> 0..1 and a window whose reset time has passed -> reset, used 0
QuotaWindow makeWindow(int minutes, double usedPercent, qint64 resetsAtMs, qint64 nowMs);
// seconds since epoch (number or numeric string) or an ISO date -> ms, 0 when absent
qint64 epochMs(const QJsonValue &v);

struct ClaudeStatus {
    QList<QuotaWindow> windows; // rate_limits.five_hour / seven_day
    QString model;
    qint64 receivedAt = 0;      // token-tracker's _received_at, 0 when absent
};
// Claude Code's statusLine input (as a statusline script persists it): rate_limits.{five_hour,seven_day}.
// {used_percentage, resets_at}. nullopt when the text is not a statusline object
std::optional<ClaudeStatus> parseClaudeStatus(const QByteArray &json, qint64 nowMs);

struct CodexLimits {
    bool sawTokenCount = false; // a token_count event was in the text
    QList<QuotaWindow> windows; // primary / secondary of the last one that had any
    QString plan;
    qint64 at = 0;              // that event's timestamp
};
// The tail of a Codex rollout jsonl: the last event_msg/token_count whose rate_limits has primary or secondary.
// Lines cut by the tail and lines that are not JSON are skipped
CodexLimits parseCodexRollout(const QByteArray &text, qint64 nowMs);
// session_meta.payload.model_provider of the rollout's first line ("openai", "magpie"), empty when absent
QString codexModelProvider(const QByteArray &firstLine);
// rollout-*.jsonl under sessions/YYYY/MM/DD, newest day first and newest mtime first within a day, at most max
QStringList codexRollouts(const QString &sessionsDir, int max);

// DeepSeek GET /user/balance: {is_available, balance_infos: [{currency, total_balance, granted_balance,
// topped_up_balance}]}. nullopt when the reply is not that shape
std::optional<QuotaSource> parseDeepseekBalance(const QByteArray &json);

// Highest used fraction among windows that know it, -1 when none
double maxUsed(const QList<QuotaSource> &sources, QString *who = nullptr);
// The pill shows quota when a window is at or over alertPct, or is at least half used and resets within soonMin,
// or a balance is unusable
bool quotaAlert(const QList<QuotaSource> &sources, qint64 nowMs, int alertPct, int soonMin);
// The next moment quotaAlert or a window's reset can change by the clock alone (a reset, or entering the soon
// span), 0 when none: the provider's one single-shot timer
qint64 nextQuotaChange(const QList<QuotaSource> &sources, qint64 nowMs, int soonMin);

} // namespace island
