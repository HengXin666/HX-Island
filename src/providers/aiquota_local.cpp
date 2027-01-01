// AI quota from magpie (喜鹊), CC Switch and the relays Claude Code / Codex are pointed at (aiquota_local.h)
#include "aiquota_local.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QVariant>
#include <cmath>
#include <sqlite3.h>

namespace island {

namespace {

const QString kMagpie = QStringLiteral("喜鹊");

QJsonObject object(const QByteArray &json) {
    QJsonParseError err{};
    const auto doc = QJsonDocument::fromJson(json, &err);
    return err.error == QJsonParseError::NoError && doc.isObject() ? doc.object() : QJsonObject();
}

double num(const QJsonValue &v, double fallback = -1) {
    if (v.isDouble())
        return v.toDouble();
    bool ok = false;
    const double d = v.toString().toDouble(&ok);
    return ok ? d : fallback;
}

QString money(double usd) { return QStringLiteral("$%1").arg(usd, 0, 'f', 2); }

// the usage windows of one magpie account: windows with a limit or a used percentage become rings (the main ones
// first, magpie's "aside" ones after); a window that only carries a balance becomes the account's balance
void magpieWindows(const QJsonArray &arr, qint64 now, QuotaSource &s) {
    QList<QuotaWindow> main, aside;
    QStringList balances;
    for (const auto &v : arr) {
        const QJsonObject w = v.toObject();
        const QString name = w.value(QLatin1String("name")).toString();
        const double used = num(w.value(QLatin1String("used")));
        const bool hasLimit = num(w.value(QLatin1String("limit"))) > 0;
        const QString balanceText = w.value(QLatin1String("balanceText")).toString();
        if (!hasLimit && !balanceText.isEmpty()) {
            const QString unit = w.value(QLatin1String("unit")).toString();
            balances << (unit.isEmpty() ? balanceText : balanceText + QLatin1Char(' ') + unit);
            continue;
        }
        if (used < 0)
            continue;
        QuotaWindow q;
        q.label = name;
        q.used = qBound(0.0, used / 100.0, 1.0);
        q.resetsAt = parseMagpieTime(w.value(QLatin1String("resetsAt")).toString());
        if (q.resetsAt > 0 && q.resetsAt <= now) {
            q.reset = true; // magpie has not read it since the reset
            q.used = 0;
        }
        (w.value(QLatin1String("aside")).toBool() ? aside : main).append(q);
    }
    s.windows = main + aside;
    if (!balances.isEmpty() && s.balance.isEmpty())
        s.balance = balances.first();
}

QuotaSource magpieAccount(const QJsonObject &q, const QString &iconsDir, qint64 now, bool cached) {
    QuotaSource s;
    const QString provider = q.value(QLatin1String("provider")).toString();
    s.name = q.value(QLatin1String("name")).toString(provider);
    s.plan = q.value(QLatin1String("plan")).toString();
    s.origin = kMagpie;
    s.account = maskAccount(q.value(QLatin1String("user")).toString());
    const QString icon = q.value(QLatin1String("icon")).toString();
    s.icon = magpieIconUrl(icon, iconsDir);
    s.brand = brandKey(provider);
    if (s.brand.isEmpty())
        s.brand = brandKey(icon);
    if (s.icon.isEmpty() && s.brand.isEmpty())
        s.icon = QStringLiteral("image://appicon/magpie"); // magpie's own mark for an account it knows no logo of
    const QJsonValue bal = q.value(QLatin1String("balance"));
    if (bal.isString())
        s.balance = bal.toString();
    else if (bal.isDouble())
        s.balance = money(bal.toDouble());
    magpieWindows(q.value(QLatin1String("windows")).toArray(), now, s);
    s.updatedAt = parseMagpieTime(q.value(QLatin1String("readAt")).toString());
    if (s.updatedAt <= 0)
        s.updatedAt = parseMagpieTime(q.value(QLatin1String("asOf")).toString());
    const QString error = q.value(QLatin1String("error")).toString();
    const QString readError = q.value(QLatin1String("readError")).toString();
    if (!error.isEmpty()) {
        s.status = QStringLiteral("喜鹊: 账号不可用");
        s.note = error.left(160); // magpie's own words (sign in again ...); not an alert: nothing runs out
    } else if (!readError.isEmpty()) {
        s.status = QStringLiteral("喜鹊读取失败 · 显示上次的额度");
    }
    if (cached)
        s.status = QStringLiteral("喜鹊未运行 · 缓存");
    if (!s.hasData() && s.note.isEmpty())
        s.note = QStringLiteral("喜鹊还没有读到这个账号的额度");
    return s;
}

// a key of the TOML section [<section>] (no TOML parser: the keys read here are flat strings in their section)
QString tomlSectionValue(const QString &toml, const QString &section, const QString &key) {
    bool in = false;
    static const QRegularExpression head(QStringLiteral(R"(^\s*\[([^\]]+)\]\s*$)"));
    static const QRegularExpression kv(QStringLiteral(R"re(^\s*([A-Za-z0-9_.-]+)\s*=\s*"([^"]*)")re"));
    for (const auto &line : toml.split(QLatin1Char('\n'))) {
        const auto h = head.match(line);
        if (h.hasMatch()) {
            QString name = h.captured(1).trimmed();
            name.remove(QLatin1Char('"'));
            in = name == section;
            continue;
        }
        const auto m = kv.match(line);
        if (in && m.hasMatch() && m.captured(1) == key)
            return m.captured(2);
    }
    return {};
}

QString topLevel(const QString &toml, const QString &key) {
    static const QRegularExpression head(QStringLiteral(R"(^\s*\[)"));
    static const QRegularExpression kv(QStringLiteral(R"re(^\s*([A-Za-z0-9_.-]+)\s*=\s*"([^"]*)")re"));
    for (const auto &line : toml.split(QLatin1Char('\n'))) {
        if (head.match(line).hasMatch())
            break;
        const auto m = kv.match(line);
        if (m.hasMatch() && m.captured(1) == key)
            return m.captured(2);
    }
    return {};
}

} // namespace

qint64 parseMagpieTime(const QString &text) {
    const QString t = text.trimmed();
    if (t.isEmpty())
        return 0;
    // "Mon 2026-12-28 2:48 AM (UTC+08:00)"
    static const QRegularExpression re(QStringLiteral(
        R"(^(?:[A-Za-z]{3}\s+)?(\d{4})-(\d{2})-(\d{2})\s+(\d{1,2}):(\d{2})(?::(\d{2}))?\s*(AM|PM)?\s*(?:\(UTC([+-])(\d{2}):(\d{2})\))?$)"));
    const auto m = re.match(t);
    if (m.hasMatch()) {
        int hour = m.captured(4).toInt();
        const QString ampm = m.captured(7);
        if (ampm == QLatin1String("PM") && hour < 12)
            hour += 12;
        if (ampm == QLatin1String("AM") && hour == 12)
            hour = 0;
        const QDate d(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
        const QTime tm(hour, m.captured(5).toInt(), m.captured(6).toInt());
        if (!d.isValid() || !tm.isValid())
            return 0;
        if (!m.captured(8).isEmpty()) {
            const int off = (m.captured(9).toInt() * 60 + m.captured(10).toInt()) * 60 * (m.captured(8) == QLatin1String("-") ? -1 : 1);
            return QDateTime(d, tm, QTimeZone::fromSecondsAheadOfUtc(off)).toMSecsSinceEpoch();
        }
        return QDateTime(d, tm).toMSecsSinceEpoch();
    }
    QDateTime iso = QDateTime::fromString(t, Qt::ISODateWithMs);
    if (!iso.isValid())
        iso = QDateTime::fromString(t, Qt::ISODate);
    return iso.isValid() ? iso.toMSecsSinceEpoch() : 0;
}

QString magpieIconUrl(const QString &icon, const QString &iconsDir) {
    if (!icon.startsWith(QLatin1String("file:")))
        return {};
    const QString name = icon.mid(5);
    if (name.isEmpty() || name.contains(QLatin1Char('/')) || name.contains(QLatin1String("..")))
        return {};
    const QString path = iconsDir + QLatin1Char('/') + name;
    return QFileInfo(path).isFile() ? QUrl::fromLocalFile(path).toString() : QString();
}

QString brandKey(const QString &providerOrIcon) {
    QString k = providerOrIcon.toLower();
    k.remove(QLatin1String("-color"));
    static const QStringList known{QStringLiteral("antigravity"), QStringLiteral("claude"), QStringLiteral("codex"),
                                   QStringLiteral("deepseek"),    QStringLiteral("gemini"), QStringLiteral("glm"),
                                   QStringLiteral("grokbot"),     QStringLiteral("kimi"),   QStringLiteral("kiro"),
                                   QStringLiteral("minimax"),     QStringLiteral("opencode"), QStringLiteral("workbuddy"),
                                   QStringLiteral("zcode")};
    for (const auto &b : known)
        if (k == b || k.startsWith(b + QLatin1Char('-')) || k.startsWith(b + QLatin1Char('_')))
            return b;
    if (k == QLatin1String("anthropic"))
        return QStringLiteral("claude");
    if (k == QLatin1String("openai"))
        return QStringLiteral("codex");
    if (k == QLatin1String("grok") || k == QLatin1String("xai"))
        return QStringLiteral("grokbot");
    return {};
}

QString maskAccount(const QString &user) {
    const QString u = user.trimmed();
    if (u.isEmpty())
        return {};
    const int at = u.indexOf(QLatin1Char('@'));
    const QString local = at >= 0 ? u.left(at) : u;
    const QString domain = at >= 0 ? u.mid(at) : QString();
    if (local.size() <= 3)
        return local.left(1) + QStringLiteral("…") + domain;
    return local.left(2) + QStringLiteral("…") + local.right(1) + domain;
}

QList<QuotaSource> parseMagpieQuotas(const QByteArray &json, const QString &iconsDir, qint64 nowMs) {
    const QJsonObject root = object(json);
    QList<QuotaSource> out;
    QList<QJsonObject> accounts;
    bool cached = false;
    if (root.value(QLatin1String("data")).isArray()) {
        for (const auto &v : root.value(QLatin1String("data")).toArray())
            if (v.isObject())
                accounts << v.toObject();
    } else {
        cached = true; // quotas.json: {"<provider>/<user>": {at, quota: {...}}}
        for (auto it = root.begin(); it != root.end(); ++it) {
            const QJsonObject q = it.value().toObject().value(QLatin1String("quota")).toObject();
            if (!q.isEmpty())
                accounts << q;
        }
    }
    QHash<QString, int> seen;
    for (const auto &q : std::as_const(accounts)) {
        QuotaSource s = magpieAccount(q, iconsDir, nowMs, cached);
        const QString provider = q.value(QLatin1String("provider")).toString();
        const int n = seen.value(provider);
        seen.insert(provider, n + 1);
        s.id = QStringLiteral("magpie:%1:%2").arg(provider).arg(n);
        out << s;
    }
    return out;
}

QUrl magpieGateway(const QByteArray &gatewayJson) {
    const QString addr = object(gatewayJson).value(QLatin1String("addr")).toString();
    if (addr.isEmpty())
        return {};
    const QUrl url(QStringLiteral("http://") + addr);
    if (!url.isValid() || url.host().isEmpty())
        return {};
    const QHostAddress host(url.host());
    if (url.host() != QLatin1String("localhost") && !host.isLoopback())
        return {}; // the island only asks magpie on this machine
    return url;
}

bool AiRoute::isLoopback() const {
    const QString h = base.host();
    return h == QLatin1String("localhost") || QHostAddress(h).isLoopback();
}

std::optional<AiRoute> ccSwitchRoute(const QString &app, const QString &name, const QByteArray &settingsConfig) {
    const QJsonObject sc = object(settingsConfig);
    AiRoute r;
    r.app = app;
    r.origin = QStringLiteral("CC Switch");
    r.name = name;
    if (app == QLatin1String("claude")) {
        const QJsonObject env = sc.value(QLatin1String("env")).toObject();
        r.base = QUrl(env.value(QLatin1String("ANTHROPIC_BASE_URL")).toString());
        r.key = env.value(QLatin1String("ANTHROPIC_AUTH_TOKEN")).toString();
        if (r.key.isEmpty())
            r.key = env.value(QLatin1String("ANTHROPIC_API_KEY")).toString();
    } else if (app == QLatin1String("codex")) {
        const QString toml = sc.value(QLatin1String("config")).toString();
        const QString provider = topLevel(toml, QStringLiteral("model_provider"));
        QString base = provider.isEmpty() ? QString()
                                          : tomlSectionValue(toml, QStringLiteral("model_providers.") + provider,
                                                             QStringLiteral("base_url"));
        if (base.isEmpty()) {
            static const QRegularExpression any(QStringLiteral(R"re(base_url\s*=\s*"([^"]+)")re"));
            base = any.match(toml).captured(1);
        }
        r.base = QUrl(base);
        r.key = sc.value(QLatin1String("auth")).toObject().value(QLatin1String("OPENAI_API_KEY")).toString();
    } else {
        return std::nullopt;
    }
    if (!r.base.isValid() || r.base.host().isEmpty())
        return std::nullopt;
    if (r.name.isEmpty())
        r.name = r.base.host();
    return r;
}

QList<AiRoute> readCcSwitch(const QString &dbPath) {
    QList<AiRoute> out;
    if (!QFileInfo(dbPath).isFile())
        return out;
    // read only, never creates or migrates anything; CC Switch may be writing (WAL): a short busy wait
    sqlite3 *db = nullptr;
    if (sqlite3_open_v2(QFile::encodeName(dbPath).constData(), &db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
        sqlite3_close(db);
        return out;
    }
    sqlite3_busy_timeout(db, 200);
    sqlite3_stmt *st = nullptr;
    const char *sql = "SELECT app_type, name, settings_config, website_url FROM providers "
                      "WHERE is_current = 1 AND app_type IN ('claude', 'codex') ORDER BY app_type";
    if (sqlite3_prepare_v2(db, sql, -1, &st, nullptr) == SQLITE_OK) {
        const auto text = [st](int col) {
            const auto *t = reinterpret_cast<const char *>(sqlite3_column_text(st, col));
            return t ? QString::fromUtf8(t, sqlite3_column_bytes(st, col)) : QString();
        };
        while (sqlite3_step(st) == SQLITE_ROW) {
            auto r = ccSwitchRoute(text(0), text(1), text(2).toUtf8());
            if (r) {
                r->website = text(3);
                out << *r;
            }
        }
    }
    sqlite3_finalize(st);
    sqlite3_close(db);
    return out;
}

std::optional<AiRoute> claudeRoute(const QByteArray &settingsJson) {
    const QJsonObject env = object(settingsJson).value(QLatin1String("env")).toObject();
    AiRoute r;
    r.app = QStringLiteral("claude");
    r.origin = QStringLiteral("Claude Code 设置");
    r.base = QUrl(env.value(QLatin1String("ANTHROPIC_BASE_URL")).toString());
    r.key = env.value(QLatin1String("ANTHROPIC_AUTH_TOKEN")).toString();
    if (r.key.isEmpty())
        r.key = env.value(QLatin1String("ANTHROPIC_API_KEY")).toString();
    if (!r.base.isValid() || r.base.host().isEmpty())
        return std::nullopt;
    r.name = r.base.host();
    return r;
}

std::optional<AiRoute> codexRoute(const QByteArray &configToml) {
    const QString toml = QString::fromUtf8(configToml);
    const QString provider = topLevel(toml, QStringLiteral("model_provider"));
    if (provider.isEmpty() || provider == QLatin1String("openai"))
        return std::nullopt; // the official login: aiquota's Codex reader
    const QString section = QStringLiteral("model_providers.") + provider;
    AiRoute r;
    r.app = QStringLiteral("codex");
    r.origin = QStringLiteral("Codex 设置");
    r.base = QUrl(tomlSectionValue(toml, section, QStringLiteral("base_url")));
    if (!r.base.isValid() || r.base.host().isEmpty())
        return std::nullopt;
    const QString envKey = tomlSectionValue(toml, section, QStringLiteral("env_key"));
    // only the key this provider is configured with (its env_key). Never ~/.codex/auth.json: that is the official
    // OpenAI key and must not go to a third-party relay
    if (!envKey.isEmpty())
        r.key = qEnvironmentVariable(envKey.toUtf8().constData());
    const QString display = tomlSectionValue(toml, section, QStringLiteral("name"));
    r.name = display.isEmpty() ? r.base.host() : display;
    return r;
}

QUrl relayRoot(const QUrl &base) {
    QUrl u;
    u.setScheme(base.scheme().isEmpty() ? QStringLiteral("https") : base.scheme());
    u.setHost(base.host());
    if (base.port() > 0)
        u.setPort(base.port());
    return u;
}

std::optional<QuotaSource> parseNewApiTokenUsage(const QByteArray &json) {
    const QJsonObject root = object(json);
    const bool ok = root.value(QLatin1String("code")).toBool(root.value(QLatin1String("success")).toBool(false))
                    || root.value(QLatin1String("code")).toInt(-1) == 0;
    const QJsonObject d = root.value(QLatin1String("data")).toObject();
    if (!ok || !d.contains(QLatin1String("total_used")))
        return std::nullopt;
    constexpr double kPerUsd = 500000.0; // new-api / one-api quota units
    QuotaSource s;
    const double granted = num(d.value(QLatin1String("total_granted")), 0);
    const double used = num(d.value(QLatin1String("total_used")), 0);
    const double avail = num(d.value(QLatin1String("total_available")), granted - used);
    const bool unlimited = d.value(QLatin1String("unlimited_quota")).toBool();
    if (unlimited) {
        s.balance = QStringLiteral("不限额");
        s.note = QStringLiteral("已用 %1").arg(money(used / kPerUsd));
    } else {
        s.balance = money(avail / kPerUsd);
        if (granted > 0) {
            QuotaWindow w;
            w.label = QStringLiteral("额度");
            w.used = qBound(0.0, used / granted, 1.0);
            const qint64 exp = qint64(num(d.value(QLatin1String("expires_at")), 0));
            w.resetsAt = exp > 0 ? exp * 1000 : 0;
            s.windows << w;
        }
        s.note = QStringLiteral("已用 %1").arg(money(used / kPerUsd));
        s.alert = avail <= 0;
    }
    return s;
}

std::optional<QuotaSource> parseBillingUsage(const QByteArray &subscription, const QByteArray &usage) {
    const QJsonObject sub = object(subscription);
    const double limit = num(sub.value(QLatin1String("hard_limit_usd")));
    if (limit < 0)
        return std::nullopt;
    const double usedUsd = num(object(usage).value(QLatin1String("total_usage")), 0) / 100.0;
    QuotaSource s;
    s.balance = money(std::max(0.0, limit - usedUsd));
    s.note = QStringLiteral("已用 %1 / %2").arg(money(usedUsd), money(limit));
    if (limit > 0 && limit < 1e8) {
        QuotaWindow w;
        w.label = QStringLiteral("额度");
        w.used = qBound(0.0, usedUsd / limit, 1.0);
        const qint64 until = qint64(num(sub.value(QLatin1String("access_until")), 0));
        w.resetsAt = until > 0 ? until * 1000 : 0;
        s.windows << w;
    }
    s.alert = limit - usedUsd <= 0;
    return s;
}

} // namespace island
