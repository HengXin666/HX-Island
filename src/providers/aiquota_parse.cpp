// AI quota parsing: Claude Code statusline JSON, Codex rollout jsonl, DeepSeek balance (aiquota_parse.h)
#include "aiquota_parse.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantList>
#include <algorithm>

namespace island {

namespace {

QJsonObject parseObject(const QByteArray &line) {
    QJsonParseError err{};
    const auto doc = QJsonDocument::fromJson(line, &err);
    return err.error == QJsonParseError::NoError && doc.isObject() ? doc.object() : QJsonObject();
}

bool isNumber(const QJsonValue &v) {
    if (v.isDouble())
        return true;
    bool ok = false;
    v.toString().toDouble(&ok);
    return v.isString() && ok;
}

double number(const QJsonValue &v) { return v.isDouble() ? v.toDouble() : v.toString().toDouble(); }

// DigitDirs("2026") newest first
QStringList digitDirs(const QString &dir) {
    QStringList out;
    for (const auto &n : QDir(dir).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed)) {
        if (!n.isEmpty() && std::all_of(n.cbegin(), n.cend(), [](QChar c) { return c.isDigit(); }))
            out.append(n);
    }
    return out;
}

QString currencySign(const QString &code) {
    if (code == QLatin1String("CNY"))
        return QStringLiteral("¥");
    if (code == QLatin1String("USD"))
        return QStringLiteral("$");
    return code + QLatin1Char(' ');
}

} // namespace

QVariantMap QuotaSource::toVariantMap() const {
    QVariantList ws;
    for (const auto &w : windows)
        ws.append(QVariantMap{{QStringLiteral("label"), w.label},
                              {QStringLiteral("minutes"), w.minutes},
                              {QStringLiteral("used"), w.used},
                              {QStringLiteral("resetsAt"), w.resetsAt},
                              {QStringLiteral("reset"), w.reset}});
    return {{QStringLiteral("id"), id},
            {QStringLiteral("name"), name},
            {QStringLiteral("windows"), ws},
            {QStringLiteral("plan"), plan},
            {QStringLiteral("model"), model},
            {QStringLiteral("balance"), balance},
            {QStringLiteral("note"), note},
            {QStringLiteral("updatedAt"), updatedAt},
            {QStringLiteral("alert"), alert},
            {QStringLiteral("origin"), origin},
            {QStringLiteral("account"), account},
            {QStringLiteral("provider"), brand.isEmpty() ? id : brand},
            {QStringLiteral("icon"), icon},
            {QStringLiteral("status"), status}};
}

QString windowLabel(int minutes) {
    if (minutes == 300)
        return QStringLiteral("5 小时");
    if (minutes == 10080)
        return QStringLiteral("每周");
    if (minutes > 0 && minutes % 1440 == 0)
        return QStringLiteral("%1 天").arg(minutes / 1440);
    if (minutes > 0 && minutes % 60 == 0)
        return QStringLiteral("%1 小时").arg(minutes / 60);
    if (minutes > 0)
        return QStringLiteral("%1 分钟").arg(minutes);
    return QStringLiteral("额度");
}

QuotaWindow makeWindow(int minutes, double usedPercent, qint64 resetsAtMs, qint64 nowMs) {
    QuotaWindow w;
    w.minutes = minutes;
    w.label = windowLabel(minutes);
    w.used = usedPercent >= 0 ? qBound(0.0, usedPercent / 100.0, 1.0) : -1.0;
    w.resetsAt = resetsAtMs;
    if (resetsAtMs > 0 && resetsAtMs <= nowMs) {
        // the record predates the reset: the window starts over empty
        w.reset = true;
        w.used = 0.0;
    }
    return w;
}

qint64 epochMs(const QJsonValue &v) {
    if (isNumber(v)) {
        const double n = number(v);
        // seconds; a value already in ms (> year 5000 in seconds) is taken as is
        return n > 1e11 ? qint64(n) : qint64(n * 1000.0);
    }
    if (v.isString()) {
        const auto dt = QDateTime::fromString(v.toString(), Qt::ISODateWithMs);
        if (dt.isValid())
            return dt.toMSecsSinceEpoch();
    }
    return 0;
}

std::optional<ClaudeStatus> parseClaudeStatus(const QByteArray &json, qint64 nowMs) {
    const QJsonObject o = parseObject(json);
    if (o.isEmpty() || !(o.contains(QLatin1String("session_id")) || o.contains(QLatin1String("rate_limits"))
                         || o.contains(QLatin1String("model"))))
        return std::nullopt;
    ClaudeStatus s;
    const QJsonObject model = o.value(QLatin1String("model")).toObject();
    s.model = model.value(QLatin1String("display_name")).toString(model.value(QLatin1String("id")).toString());
    s.receivedAt = epochMs(o.value(QLatin1String("_received_at")));
    const QJsonObject rl = o.value(QLatin1String("rate_limits")).toObject();
    const std::pair<const char *, int> keys[] = {{"five_hour", 300}, {"seven_day", 10080}};
    for (const auto &[key, minutes] : keys) {
        const QJsonObject e = rl.value(QLatin1String(key)).toObject();
        const QJsonValue pct = e.value(QLatin1String("used_percentage"));
        if (!isNumber(pct))
            continue;
        s.windows.append(makeWindow(minutes, number(pct), epochMs(e.value(QLatin1String("resets_at"))), nowMs));
    }
    return s;
}

CodexLimits parseCodexRollout(const QByteArray &text, qint64 nowMs) {
    CodexLimits out;
    const QList<QByteArray> lines = text.split('\n');
    for (auto it = lines.crbegin(); it != lines.crend(); ++it) {
        if (!it->contains("token_count"))
            continue;
        const QJsonObject o = parseObject(*it);
        const QJsonObject p = o.value(QLatin1String("payload")).toObject();
        if (o.value(QLatin1String("type")).toString() != QLatin1String("event_msg")
            || p.value(QLatin1String("type")).toString() != QLatin1String("token_count"))
            continue;
        out.sawTokenCount = true;
        const QJsonObject rl = p.value(QLatin1String("rate_limits")).toObject();
        const qint64 at = epochMs(o.value(QLatin1String("timestamp")));
        QList<QuotaWindow> windows;
        for (const char *key : {"primary", "secondary"}) {
            const QJsonObject w = rl.value(QLatin1String(key)).toObject();
            const QJsonValue pct = w.value(QLatin1String("used_percent"));
            if (!isNumber(pct))
                continue;
            qint64 resets = epochMs(w.value(QLatin1String("resets_at")));
            if (resets == 0 && isNumber(w.value(QLatin1String("resets_in_seconds"))) && at > 0)
                resets = at + qint64(number(w.value(QLatin1String("resets_in_seconds"))) * 1000.0);
            windows.append(makeWindow(w.value(QLatin1String("window_minutes")).toInt(), number(pct), resets, nowMs));
        }
        if (windows.isEmpty())
            continue;
        // shorter window first: 5 小时 above 每周
        std::stable_sort(windows.begin(), windows.end(),
                         [](const QuotaWindow &a, const QuotaWindow &b) { return a.minutes < b.minutes; });
        out.windows = windows;
        out.plan = rl.value(QLatin1String("plan_type")).toString();
        out.at = at;
        return out;
    }
    return out;
}

QString codexModelProvider(const QByteArray &firstLine) {
    const QJsonObject o = parseObject(firstLine.split('\n').value(0));
    if (o.value(QLatin1String("type")).toString() != QLatin1String("session_meta"))
        return {};
    return o.value(QLatin1String("payload")).toObject().value(QLatin1String("model_provider")).toString();
}

QStringList codexRollouts(const QString &sessionsDir, int max) {
    QStringList out;
    for (const auto &y : digitDirs(sessionsDir)) {
        const QString yd = sessionsDir + QLatin1Char('/') + y;
        for (const auto &m : digitDirs(yd)) {
            const QString md = yd + QLatin1Char('/') + m;
            for (const auto &d : digitDirs(md)) {
                const QString dd = md + QLatin1Char('/') + d;
                const auto files = QDir(dd).entryInfoList({QStringLiteral("rollout-*.jsonl")}, QDir::Files, QDir::Time);
                for (const auto &fi : files) {
                    out.append(fi.absoluteFilePath());
                    if (out.size() >= max)
                        return out;
                }
            }
        }
    }
    return out;
}

std::optional<QuotaSource> parseDeepseekBalance(const QByteArray &json) {
    const QJsonObject o = parseObject(json);
    if (!o.value(QLatin1String("balance_infos")).isArray())
        return std::nullopt;
    QuotaSource s;
    s.id = QStringLiteral("deepseek");
    s.name = QStringLiteral("DeepSeek");
    s.alert = !o.value(QLatin1String("is_available")).toBool(true);
    QStringList totals, parts;
    for (const auto &v : o.value(QLatin1String("balance_infos")).toArray()) {
        const QJsonObject b = v.toObject();
        const QString sign = currencySign(b.value(QLatin1String("currency")).toString());
        totals << sign + b.value(QLatin1String("total_balance")).toString();
        const QString granted = b.value(QLatin1String("granted_balance")).toString();
        const QString topped = b.value(QLatin1String("topped_up_balance")).toString();
        if (!granted.isEmpty() || !topped.isEmpty())
            parts << QStringLiteral("充值 %1%2 · 赠送 %1%3").arg(sign, topped, granted);
    }
    s.balance = totals.join(QStringLiteral(" / "));
    s.note = s.alert ? QStringLiteral("余额不足, 暂停调用") : parts.join(QStringLiteral("; "));
    return s;
}

double maxUsed(const QList<QuotaSource> &sources, QString *who) {
    double best = -1.0;
    for (const auto &s : sources) {
        for (const auto &w : s.windows) {
            if (w.used > best) {
                best = w.used;
                if (who)
                    *who = s.name + QLatin1Char(' ') + w.label;
            }
        }
    }
    return best;
}

bool quotaAlert(const QList<QuotaSource> &sources, qint64 nowMs, int alertPct, int soonMin) {
    for (const auto &s : sources) {
        if (s.alert)
            return true;
        for (const auto &w : s.windows) {
            if (w.used < 0 || w.reset)
                continue;
            if (w.used * 100.0 >= alertPct)
                return true;
            if (w.used >= 0.5 && w.resetsAt > nowMs && w.resetsAt - nowMs <= qint64(soonMin) * 60000)
                return true;
        }
    }
    return false;
}

qint64 nextQuotaChange(const QList<QuotaSource> &sources, qint64 nowMs, int soonMin) {
    qint64 next = 0;
    const auto consider = [&](qint64 t) {
        if (t > nowMs && (next == 0 || t < next))
            next = t;
    };
    for (const auto &s : sources) {
        for (const auto &w : s.windows) {
            if (w.reset || w.resetsAt <= 0)
                continue;
            consider(w.resetsAt);
            if (w.used >= 0.5)
                consider(w.resetsAt - qint64(soonMin) * 60000);
        }
    }
    return next;
}

} // namespace island
