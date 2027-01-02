// notify_parse: the notification inbox without D-Bus. A verification code in a notification's text, and the per-app
// unread book the notify provider turns into the island's inbox card and its 复制 card (docs/providers.md, notify).
//   NoticeBook book; book.add({.id = 7, .app = "wechat", .appName = "微信", .summary = "妈妈", .at = now});
//   const auto otp = findOtp("【腾讯云】", "验证码 482910，5 分钟内有效"); // otp->code "482910"
#pragma once

#include <QList>
#include <QString>
#include <QVariantList>
#include <optional>

#include "../core/card.h"

namespace island {

struct Otp {
    QString code;
    bool operator==(const Otp &) const = default;
};

// The code in a notification: a run of 4 to 8 digits, or of capitals and digits with at least one digit, at most
// 40 characters from a keyword (验证码 校验码 动态码 确认码 code OTP passcode PIN ...); the closest one wins, a pure
// number before a mixed one. Prices, years in dates, times and phone numbers are not codes. Markup is ignored
std::optional<Otp> findOtp(const QString &summary, const QString &body);
// "482910" -> "••••••" (daozai mail_privacy.rs): what previews show instead of the code, whatever its length
QString maskOtp(const QString &code);
// what the banner shows instead of the body while providers.notify.show_body is off
QString bodyHiddenText();
// the text with every occurrence of the code masked
QString maskIn(const QString &text, const QString &code);
// notification body markup (<b>, <a href>, &amp;) as plain text, whitespace runs collapsed
QString plainText(const QString &markup);
// notification body markup as Qt StyledText that is safe to show: text is escaped, only <b> <i> <u> <br> and
// <a href> with an http, https or mailto link survive (balanced), bare http(s) links become links, line breaks
// become <br>; every occurrence of `code` (a verification code) is masked. img, script, style and any other tag
// is dropped, its text kept
QString safeRichText(const QString &markup, const QString &code = {});

struct Notice {
    quint32 id = 0;      // the server's id, from its reply to Notify
    QString app;         // the app's key: the desktop entry, else the app name, lowercase
    QString appName;     // shown: the desktop entry's Name, else the app name
    QString icon;        // CardIcon form: "app:<theme name>" or "file://<path>", may be empty
    QString desktopEntry;
    QString summary;     // plain text, the code already masked
    QString body;        // plain text, the code already masked
    QString rich;        // safeRichText of the body (links, bold), the code already masked
    bool hasDefault = false; // the notification has a "default" action (a click on it opens the chat)
    qint64 at = 0;       // ms
    bool operator==(const Notice &) const = default;
};

struct AppGroup {
    QString app;
    QString appName;
    QString icon;
    QString desktopEntry;
    QList<Notice> notices; // newest first, at most NoticeBook::kKeep; the unread count is their number
    qint64 latest() const { return notices.isEmpty() ? 0 : notices.first().at; }
};

// What is unread, per app. Read = the user dismissed or clicked the notification (NotificationClosed reason 2,
// ActionInvoked), the app withdrew it (reason 3, QQ does when the chat is read), or the user opened or cleared the
// app on the island. A popup that only timed out (reason 1) stays unread
class NoticeBook {
public:
    static constexpr int kKeep = 99;

    // a new notification, or (replaces = an id already in) the same one updated in place, which does not count again
    void add(const Notice &n, quint32 replaces = 0);
    // false when nothing changed
    bool closed(quint32 id, quint32 reason);
    bool invoked(quint32 id);
    bool clear(const QString &app);
    bool clearAll();
    const AppGroup *group(const QString &app) const;
    // newest app first
    QList<AppGroup> groups() const;
    int unread() const;
    bool isEmpty() const { return m_groups.isEmpty(); }

private:
    bool remove(quint32 id);
    QList<AppGroup> m_groups;
};

// One desktop notification as the island's drop-down banner (notify/banner)
struct Banner {
    Notice notice;
    QString rich;             // safeRichText(body)
    QString image;            // a picture the notification carries: file:// URL or data:image/png URL; empty = none
    QList<std::pair<QString, QString>> actions; // key, label; "default" is kept out (a click on the banner)
    bool hasDefault = false;
    int urgency = 1;          // the hint: 0 low, 1 normal, 2 critical
    int timeoutMs = 0;        // how long it stays; 0 = until dismissed (critical, or expire_timeout 0)
    bool operator==(const Banner &) const = default;
};
// How long a banner stays: expire_timeout when the app gave one (> 0), never for critical or 0, else `lingerMs`
// stretched by 60 ms per character of text so a long body can be read, at most 20 s
int bannerTimeout(int expireTimeout, int urgency, int lingerMs, qsizetype textLength);
// notify/banner (kind banner): title the app, subtitle the summary, value the plain body, icon the app's, urgency
// 1 (critical is detail.critical, never the reminder surface); actions "act:<key>" with their labels; detail {id, rich, image, timeoutMs, critical,
// hasDefault, queued, at, bodyHidden}. showBody false (providers.notify.show_body, default): only the app shows —
// subtitle (the sender / summary) and image empty, value bodyHiddenText() ("有新消息"), rich empty, bodyHidden true. Codes are already masked in the notice (maskIn)
Card bannerCard(const Banner &b, int queued, bool showBody);

// The inbox card (notify/inbox, kind notify): the newest app's icon and name, the total unread as value, and per
// app {app, name, icon, unread, rows: [{id, summary, body, rich, at}]} in items (rows newest first, at most `rows`;
// body and rich empty unless showBody). No card when nothing is unread
std::optional<Card> inboxCard(const NoticeBook &book, bool showBody, int rows = 3);
// The 复制 card (notify/otp, kind otp): the code as value, the app as title, urgency 2; active once copied
Card otpCard(const Otp &otp, const Notice &from, bool copied, int hideSec = 0);

} // namespace island
