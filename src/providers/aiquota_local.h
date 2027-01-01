// AI quota from what is already on this machine besides the official Claude Code / Codex records (aiquota_provider.h):
//  - 喜鹊 magpie: its gateway (~/.config/magpie/gateway.json "addr", loopback only) answers GET /v1/magpie/quotas with
//    every account it routes (windows, balance, plan, errors); when it is not running, its last cache
//    ~/.config/magpie/quotas.json is shown, marked as a cache
//  - CC Switch: ~/.cc-switch/cc-switch.db (sqlite, read only) table providers, the current Claude / Codex provider
//    (is_current) with its name, website and base URL
//  - the relays Claude Code (~/.claude/settings.json env ANTHROPIC_BASE_URL) and Codex (~/.codex/config.toml
//    model_providers.<model_provider>.base_url) are pointed at
// A relay's usage is asked of the relay itself with the key the tool already sends it (new-api / one-api
// GET /api/usage/token, then the OpenAI-style GET /v1/dashboard/billing/subscription + usage). Keys are never logged,
// never put on a card, and never sent anywhere but the host they were configured for.
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QUrl>
#include <optional>

#include "aiquota_parse.h"

namespace island {

// "Mon 2026-12-28 2:48 AM (UTC+08:00)" (magpie's time format) or an ISO date -> ms since epoch, 0 when unreadable
qint64 parseMagpieTime(const QString &text);

// magpie's icon key -> what QML can load: "file:<name>" -> file://<iconsDir>/<name>; a brand key ("workbuddy-color",
// "kiro") -> empty (the brand logo is chosen from QuotaSource::brand); empty -> empty
QString magpieIconUrl(const QString &icon, const QString &iconsDir);
// magpie's provider id / icon key -> one of the island's bundled AI logos (assets/ai-icons), empty when none fits
QString brandKey(const QString &providerOrIcon);
// "alex.r@gmail.com" -> "al…r@gmail.com": the account as the chip may show it
QString maskAccount(const QString &user);

// GET /v1/magpie/quotas ({data: [...]}) or the cache file quotas.json ({"<provider>/<user>": {quota: {...}}}) ->
// one source per account. ids are "magpie:<provider>:<n>", origin "喜鹊"
QList<QuotaSource> parseMagpieQuotas(const QByteArray &json, const QString &iconsDir, qint64 nowMs);
// ~/.config/magpie/gateway.json -> its http base ("http://127.0.0.1:3425"); empty when absent or not loopback
QUrl magpieGateway(const QByteArray &gatewayJson);

// A place a CLI is pointed at: a relay or a local gateway
struct AiRoute {
    QString app;     // claude, codex
    QString origin;  // "CC Switch", "Claude Code 设置", "Codex 设置"
    QString name;    // the provider's name as its owner named it (CC Switch), else the host
    QUrl base;       // the relay's base URL as configured
    QString key;     // the key the tool sends it (never shown, never logged)
    QString website; // CC Switch website_url

    bool operator==(const AiRoute &) const = default;
    bool isLoopback() const;
    QString host() const { return base.host(); }
};

// CC Switch's database: the current provider of each app (claude, codex) that has a base URL (official ones do not)
QList<AiRoute> readCcSwitch(const QString &dbPath);
// One providers.settings_config (JSON) of CC Switch -> base URL + key: claude env ANTHROPIC_BASE_URL +
// ANTHROPIC_AUTH_TOKEN / ANTHROPIC_API_KEY; codex config (TOML text) base_url + auth.OPENAI_API_KEY
std::optional<AiRoute> ccSwitchRoute(const QString &app, const QString &name, const QByteArray &settingsConfig);
// ~/.claude/settings.json: env ANTHROPIC_BASE_URL (+ token)
std::optional<AiRoute> claudeRoute(const QByteArray &settingsJson);
// ~/.codex/config.toml: model_provider, then [model_providers.<it>] base_url; the key only from that provider's
// env_key variable (never auth.json's official OPENAI_API_KEY; no key: 「未配置密钥」)
std::optional<AiRoute> codexRoute(const QByteArray &configToml);

// The relay's root for its management endpoints: scheme + host + port ("/v1", "/claude" ... dropped)
QUrl relayRoot(const QUrl &base);
// new-api / one-api GET /api/usage/token: {code|success, data: {total_granted, total_used, total_available,
// unlimited_quota, expires_at}} (quota units of 500000 per USD) -> balance / used. nullopt when not that shape
std::optional<QuotaSource> parseNewApiTokenUsage(const QByteArray &json);
// OpenAI-style GET /v1/dashboard/billing/subscription {hard_limit_usd, access_until} and
// /v1/dashboard/billing/usage {total_usage (cents)} -> balance. nullopt when the subscription is not that shape
std::optional<QuotaSource> parseBillingUsage(const QByteArray &subscription, const QByteArray &usage);

} // namespace island
