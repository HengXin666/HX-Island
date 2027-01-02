// notify_parse: verification codes, plain text and the unread book (no D-Bus here)
#include "notify_parse.h"

#include <QRegularExpression>
#include <algorithm>
#include <limits>

namespace island {

namespace {

const QRegularExpression &keywordRe() {
    static const QRegularExpression re(
        QStringLiteral("验证码|驗證碼|校验码|校驗碼|动态码|動態碼|动态密码|确认码|確認碼|安全码|登录码|登入码|授权码|认证码|"
                       "\\b(?:verification|verify|passcode|one[- ]time|otp|2fa|code|pin)\\b"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    return re;
}

const QRegularExpression &tokenRe() {
    // a run of ASCII letters and digits standing alone (CJK, punctuation and spaces around it are fine)
    static const QRegularExpression re(QStringLiteral("(?<![A-Za-z0-9])[A-Za-z0-9]{4,8}(?![A-Za-z0-9])"));
    return re;
}

bool isDigits(const QString &s) {
    return std::all_of(s.cbegin(), s.cend(), [](QChar c) { return c.isDigit(); });
}

// a price, a year in a date, a decimal or a time: not a code
bool looksLikeNumber(const QString &text, qsizetype at, qsizetype len) {
    const QChar before = at > 0 ? text.at(at - 1) : QChar();
    const QChar after = at + len < text.size() ? text.at(at + len) : QChar();
    const QChar after2 = at + len + 1 < text.size() ? text.at(at + len + 1) : QChar();
    static const QString money = QStringLiteral("¥￥$€£");
    if (money.contains(before) || after == u'元' || after == u'%' || after == u'年' || after == u'月' || after == u'日')
        return true;
    if ((after == u'.' || after == u',' || after == u':') && after2.isDigit())
        return true;
    if ((before == u'.' || before == u',' || before == u':') && at > 1 && text.at(at - 2).isDigit())
        return true;
    const QString tok = text.mid(at, len);
    const bool year = len == 4 && (tok.startsWith(QLatin1String("19")) || tok.startsWith(QLatin1String("20")));
    return year && (after == u'-' || after == u'/' || before == u'-' || before == u'/');
}

} // namespace

QString plainText(const QString &markup) {
    QString s = markup;
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));
    s.replace(tags, QStringLiteral(" "));
    s.replace(QLatin1String("&lt;"), QLatin1String("<"));
    s.replace(QLatin1String("&gt;"), QLatin1String(">"));
    s.replace(QLatin1String("&quot;"), QLatin1String("\""));
    s.replace(QLatin1String("&apos;"), QLatin1String("'"));
    s.replace(QLatin1String("&#39;"), QLatin1String("'"));
    s.replace(QLatin1String("&nbsp;"), QLatin1String(" "));
    s.replace(QLatin1String("&amp;"), QLatin1String("&"));
    return s.simplified();
}

namespace {

QString decodeEntities(QString s) {
    s.replace(QLatin1String("&lt;"), QLatin1String("<"));
    s.replace(QLatin1String("&gt;"), QLatin1String(">"));
    s.replace(QLatin1String("&quot;"), QLatin1String("\""));
    s.replace(QLatin1String("&apos;"), QLatin1String("'"));
    s.replace(QLatin1String("&#39;"), QLatin1String("'"));
    s.replace(QLatin1String("&nbsp;"), QLatin1String(" "));
    s.replace(QLatin1String("&amp;"), QLatin1String("&"));
    return s;
}

// escaped text with bare links turned into <a>, line breaks as <br>
QString textRun(const QString &raw, bool inLink) {
    static const QRegularExpression url(QStringLiteral("https?://[^\\s<>\"']+[^\\s<>\"'.,;:!?)\\]}，。！？）]"));
    QString out;
    qsizetype at = 0;
    if (!inLink) {
        for (auto it = url.globalMatch(raw); it.hasNext();) {
            const auto m = it.next();
            out += raw.mid(at, m.capturedStart() - at).toHtmlEscaped();
            const QString link = m.captured().toHtmlEscaped();
            out += QStringLiteral("<a href=\"%1\">%1</a>").arg(link);
            at = m.capturedEnd();
        }
    }
    out += raw.mid(at).toHtmlEscaped();
    out.replace(QLatin1String("\r\n"), QLatin1String("<br>"));
    out.replace(QLatin1Char('\n'), QLatin1String("<br>"));
    return out;
}

} // namespace

QString safeRichText(const QString &input, const QString &code) {
    static const QRegularExpression tag(QStringLiteral("<(/?)([A-Za-z][A-Za-z0-9]*)([^<>]*)>"));
    static const QRegularExpression href(QStringLiteral("href\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)'|([^\\s>]+))"),
                                         QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression hidden(QStringLiteral("<(script|style)\\b[^>]*>.*?</\\1\\s*>"),
                                           QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    QString markup = input;
    markup.remove(hidden); // what a browser would not show is not text either
    QString out;
    QStringList open; // b i u a, innermost last
    qsizetype at = 0;
    const auto text = [&](const QString &raw) {
        QString t = decodeEntities(raw);
        if (!code.isEmpty())
            t = maskIn(t, code);
        out += textRun(t, open.contains(QLatin1String("a")));
    };
    for (auto it = tag.globalMatch(markup); it.hasNext();) {
        const auto m = it.next();
        text(markup.mid(at, m.capturedStart() - at));
        at = m.capturedEnd();
        const bool closing = !m.captured(1).isEmpty();
        const QString name = m.captured(2).toLower();
        if (name == QLatin1String("br")) {
            out += QLatin1String("<br>");
        } else if (name == QLatin1String("b") || name == QLatin1String("i") || name == QLatin1String("u") ||
                   name == QLatin1String("a")) {
            if (closing) {
                const qsizetype idx = open.lastIndexOf(name);
                if (idx < 0)
                    continue;
                while (open.size() > idx)
                    out += QStringLiteral("</%1>").arg(open.takeLast());
            } else if (name == QLatin1String("a")) {
                const auto h = href.match(m.captured(3));
                QString link = h.hasMatch() ? decodeEntities(h.captured(1) + h.captured(2) + h.captured(3)).trimmed() : QString();
                const QString lower = link.toLower();
                if (open.contains(name) || !(lower.startsWith(QLatin1String("http://")) || lower.startsWith(QLatin1String("https://")) ||
                                             lower.startsWith(QLatin1String("mailto:"))))
                    continue; // no link: its text stays plain
                out += QStringLiteral("<a href=\"%1\">").arg(link.toHtmlEscaped());
                open.append(name);
            } else if (!open.contains(name)) {
                out += QStringLiteral("<%1>").arg(name);
                open.append(name);
            }
        }
        // every other tag (img, span, script, style ...) is dropped; its text stays as text
    }
    text(markup.mid(at));
    while (!open.isEmpty())
        out += QStringLiteral("</%1>").arg(open.takeLast());
    return out;
}

int bannerTimeout(int expireTimeout, int urgency, int lingerMs, qsizetype textLength) {
    if (urgency >= 2 || expireTimeout == 0)
        return 0;
    if (expireTimeout > 0)
        return expireTimeout;
    return int(std::min<qint64>(20'000, lingerMs + 60 * qint64(textLength)));
}

Card bannerCard(const Banner &b, int queued, bool showBody) {
    Card c;
    c.id = QStringLiteral("notify/banner");
    c.provider = QStringLiteral("notify");
    c.kind = QStringLiteral("banner");
    c.title = b.notice.appName;
    // 显示通知正文 off (the default, as 岛仔's notification_preview, extras.rs:765-770 where the alert's title is the app):
    // the banner says which app has something, not who sent it or what it says — no summary, no body, no picture
    c.subtitle = showBody ? b.notice.summary : QString();
    c.value = showBody ? b.notice.body : bodyHiddenText();
    c.icon = b.notice.icon;
    c.app = b.notice.desktopEntry;
    c.urgency = 1; // never the reminder surface (urgency 3) or a pill activity: the banner is its own state
    c.active = true;
    c.updatedAt = b.notice.at;
    for (const auto &[key, label] : b.actions)
        c.actions.append(Action{QStringLiteral("act:") + key, label, {}, QStringLiteral("plain")});
    c.detail = {{QStringLiteral("id"), qlonglong(b.notice.id)},
                {QStringLiteral("rich"), showBody ? b.rich : QString()},
                {QStringLiteral("bodyHidden"), !showBody},
                {QStringLiteral("image"), showBody ? b.image : QString()},
                {QStringLiteral("timeoutMs"), b.timeoutMs},
                {QStringLiteral("critical"), b.urgency >= 2},
                {QStringLiteral("hasDefault"), b.hasDefault},
                {QStringLiteral("queued"), queued},
                {QStringLiteral("at"), b.notice.at}};
    return c;
}

std::optional<Otp> findOtp(const QString &summary, const QString &body) {
    const QString text = plainText(summary) + QLatin1Char('\n') + plainText(body);
    QList<std::pair<qsizetype, qsizetype>> keys;
    for (auto it = keywordRe().globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        keys.append({m.capturedStart(), m.capturedEnd()});
    }
    if (keys.isEmpty())
        return std::nullopt;
    struct Pick {
        QString code;
        qsizetype distance;
        bool digits;
    };
    std::optional<Pick> best;
    for (auto it = tokenRe().globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        const QString tok = m.captured();
        const bool digits = isDigits(tok);
        // mixed codes are capitals and digits with a digit in them ("A7K2Q9"), never a word ("Code", "iPhone12")
        if (!digits && (tok.toUpper() != tok || std::none_of(tok.cbegin(), tok.cend(), [](QChar c) { return c.isDigit(); })))
            continue;
        if (looksLikeNumber(text, m.capturedStart(), m.capturedLength()))
            continue;
        qsizetype distance = std::numeric_limits<qsizetype>::max();
        for (const auto &[ks, ke] : keys) {
            if (m.capturedStart() < ke && ks < m.capturedEnd())
                continue; // the token is inside the keyword ("2fa")
            distance = std::min(distance, m.capturedStart() >= ke ? m.capturedStart() - ke : ks - m.capturedEnd());
        }
        if (distance > 40)
            continue;
        if (!best || (digits && !best->digits) || (digits == best->digits && distance < best->distance))
            best = Pick{tok, distance, digits};
    }
    if (!best)
        return std::nullopt;
    return Otp{best->code};
}

QString maskOtp(const QString &) {
    return QString(6, QChar(0x2022)); // daozai mail_privacy.rs mask(): six bullets, not even the code's length shows
}

QString bodyHiddenText() { return QStringLiteral("有新消息"); }

QString maskIn(const QString &text, const QString &code) {
    if (code.isEmpty())
        return text;
    QString out = text;
    return out.replace(code, maskOtp(code));
}

void NoticeBook::add(const Notice &n, quint32 replaces) {
    if (replaces != 0) {
        for (AppGroup &g : m_groups)
            for (Notice &old : g.notices)
                if (old.id == replaces) {
                    old = n;
                    std::stable_sort(g.notices.begin(), g.notices.end(), [](const Notice &a, const Notice &b) { return a.at > b.at; });
                    return;
                }
    }
    auto g = std::find_if(m_groups.begin(), m_groups.end(), [&](const AppGroup &x) { return x.app == n.app; });
    if (g == m_groups.end()) {
        m_groups.append({n.app, n.appName, n.icon, n.desktopEntry, {}});
        g = m_groups.end() - 1;
    }
    // the app's newest name and icon win (an app that learns its desktop entry late)
    if (!n.appName.isEmpty())
        g->appName = n.appName;
    if (!n.icon.isEmpty())
        g->icon = n.icon;
    if (!n.desktopEntry.isEmpty())
        g->desktopEntry = n.desktopEntry;
    g->notices.prepend(n);
    if (g->notices.size() > kKeep)
        g->notices.resize(kKeep);
}

bool NoticeBook::remove(quint32 id) {
    if (id == 0)
        return false;
    for (auto g = m_groups.begin(); g != m_groups.end(); ++g) {
        const auto before = g->notices.size();
        g->notices.removeIf([id](const Notice &x) { return x.id == id; });
        if (g->notices.size() != before) {
            if (g->notices.isEmpty())
                m_groups.erase(g);
            return true;
        }
    }
    return false;
}

bool NoticeBook::closed(quint32 id, quint32 reason) {
    return reason != 1 && remove(id); // 1: the popup expired, the user has not seen it
}

bool NoticeBook::invoked(quint32 id) { return remove(id); }

bool NoticeBook::clear(const QString &app) {
    return m_groups.removeIf([&](const AppGroup &g) { return g.app == app; }) > 0;
}

bool NoticeBook::clearAll() {
    const bool had = !m_groups.isEmpty();
    m_groups.clear();
    return had;
}

const AppGroup *NoticeBook::group(const QString &app) const {
    for (const AppGroup &g : m_groups)
        if (g.app == app)
            return &g;
    return nullptr;
}

QList<AppGroup> NoticeBook::groups() const {
    QList<AppGroup> out = m_groups;
    std::stable_sort(out.begin(), out.end(), [](const AppGroup &a, const AppGroup &b) { return a.latest() > b.latest(); });
    return out;
}

int NoticeBook::unread() const {
    int n = 0;
    for (const AppGroup &g : m_groups)
        n += int(g.notices.size());
    return n;
}

std::optional<Card> inboxCard(const NoticeBook &book, bool showBody, int rows) {
    const QList<AppGroup> groups = book.groups();
    if (groups.isEmpty())
        return std::nullopt;
    const AppGroup &top = groups.first();
    Card c;
    c.id = QStringLiteral("notify/inbox");
    c.provider = QStringLiteral("notify");
    c.kind = QStringLiteral("notify");
    c.title = top.appName;
    c.subtitle = top.notices.first().summary;
    c.icon = top.icon;
    c.value = QString::number(book.unread());
    c.urgency = 1;
    c.app = top.desktopEntry.isEmpty() ? top.app : top.desktopEntry;
    c.updatedAt = top.latest();
    c.actions = {{QStringLiteral("clear"), QStringLiteral("全部已读"), QStringLiteral("check"), QStringLiteral("plain")}};
    c.detail = {{QStringLiteral("bodyHidden"), !showBody}}; // the page says so instead of showing empty rows
    for (const AppGroup &g : groups) {
        QVariantList list;
        for (const Notice &n : g.notices.mid(0, rows))
            list.append(QVariantMap{{QStringLiteral("id"), n.id},
                                    {QStringLiteral("summary"), n.summary},
                                    {QStringLiteral("body"), showBody ? n.body : QString()},
                                    {QStringLiteral("rich"), showBody ? n.rich : QString()},
                                    {QStringLiteral("at"), n.at}});
        c.items.append(QVariantMap{{QStringLiteral("app"), g.app},
                                   {QStringLiteral("name"), g.appName},
                                   {QStringLiteral("icon"), g.icon},
                                   {QStringLiteral("unread"), int(g.notices.size())},
                                   {QStringLiteral("rows"), list}});
    }
    return c;
}

Card otpCard(const Otp &otp, const Notice &from, bool copied, int hideSec) {
    Card c;
    c.id = QStringLiteral("notify/otp");
    c.provider = QStringLiteral("notify");
    c.kind = QStringLiteral("otp");
    c.title = from.appName;
    c.subtitle = from.summary;
    c.icon = from.icon;
    c.value = otp.code;
    c.active = copied;
    c.urgency = 2;
    c.app = from.desktopEntry.isEmpty() ? from.app : from.desktopEntry;
    c.updatedAt = from.at;
    if (hideSec > 0)
        c.detail = {{QStringLiteral("hideSec"), hideSec}}; // the page counts down from updatedAt
    c.actions = {{QStringLiteral("dismiss"), QStringLiteral("关闭"), QStringLiteral("x"), QStringLiteral("plain")},
                 {QStringLiteral("copy"), copied ? QStringLiteral("已复制") : QStringLiteral("复制"), QStringLiteral("copy"),
                  QStringLiteral("primary")}};
    return c;
}

} // namespace island
