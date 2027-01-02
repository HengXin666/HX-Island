#include "ui/page_registry.h"

#include <QAbstractItemModel>

#include <algorithm>

#include "ui/hub_access.h"

namespace island {

namespace {

struct PageKinds {
    const char *key;
    QStringList kinds;
};

// qml/island.js daozaiPages kinds, same order
const QList<PageKinds> &pageKinds() {
    static const QList<PageKinds> k{
        {"music", {"media"}},
        {"focus", {"progress", "focus"}},
        {"health", {"reminder", "health"}},
        {"shelf", {"shelf", "clip"}},
        {"tasks", {"todo"}},
        {"mail", {"notify", "otp", "mail"}},
        {"quota", {"quota"}},
        {"calendar", {"agenda"}},
        {"weather", {"weather"}},
        {"time-island", {"timeisland"}},
        {"performance", {"stat"}},
        {"wireless", {"wireless", "bluetooth"}},
        {"hx-apps", {}},
    };
    return k;
}

QString str(const QVariantMap &m, const char *key) { return m.value(QLatin1String(key)).toString(); }

// qml/island.js template()
QString templateOf(const QVariantMap &c) {
    const QString kind = str(c, "kind"), provider = str(c, "provider");
    if (kind == u"quota" || kind == u"osd")
        return kind;
    if (provider == u"voice" || kind == u"voice")
        return QStringLiteral("voice");
    if (kind == u"toggle")
        return QStringLiteral("proxy");
    if (kind == u"video")
        return QStringLiteral("media");
    static const QStringList own{"media", "approval", "reminder", "progress", "agenda", "weather",
                                 "notify", "otp", "shelf", "clip"};
    return own.contains(kind) ? kind : QStringLiteral("stat");
}

bool nonEmptyList(const QVariant &v) { return v.toList().size() > 0; }

bool anyItemOfKind(const QVariantList &items, const QString &kind) {
    for (const QVariant &v : items)
        if (v.toMap().value(QStringLiteral("kind")).toString() == kind)
            return true;
    return false;
}

} // namespace

// qml/island.js hxApps / hxAppOf: the owner's HX apps by the providers their cards come from
QString hxAppOf(const QVariantMap &c) {
    const QString provider = str(c, "provider"), t = templateOf(c);
    if (t == u"osd" || (provider == u"webx" && t == u"reminder"))
        return {};
    static const QList<std::pair<const char *, QStringList>> apps{
        {"pxy", {QStringLiteral("pxy")}},
        {"idm", {QStringLiteral("dbus:hxidm"), QStringLiteral("dbus:hx-idm")}},
        {"tokei", {QStringLiteral("dbus:tokei"), QStringLiteral("dbus:hx-tokei"), QStringLiteral("dbus:hxtokei")}},
        {"hako", {QStringLiteral("hako")}},
        {"webx", {QStringLiteral("webx")}},
        {"top", {QStringLiteral("top")}},
    };
    for (const auto &[key, providers] : apps)
        if (providers.contains(provider))
            return QLatin1String(key);
    return {};
}

namespace {

// the pages one card gives something to show (docs/providers.md "Pages with nothing to show")
QStringList contributions(const QVariantMap &c) {
    const QString kind = str(c, "kind"), page = pageOfCard(c);
    const QVariantMap detail = c.value(QStringLiteral("detail")).toMap();
    QStringList out;
    if (kind == u"agenda") {
        // the agenda provider's today card carries the focus timer, water, todos and the day's events
        const QVariantList items = detail.value(QStringLiteral("items")).toList();
        out << QStringLiteral("focus");
        if (detail.value(QStringLiteral("water")).toMap().value(QStringLiteral("enabled")).toBool())
            out << QStringLiteral("health");
        if (anyItemOfKind(items, QStringLiteral("todo")))
            out << QStringLiteral("tasks");
        if (anyItemOfKind(items, QStringLiteral("event")))
            out << QStringLiteral("calendar");
        return out;
    }
    if (kind == u"osd" || page.isEmpty())
        return out;
    // a running HX app is the HX 应用 page's content; HX-Top also keeps its 系统性能 overview
    if (!hxAppOf(c).isEmpty())
        return page == u"hx-apps" ? QStringList{page} : QStringList{page, QStringLiteral("hx-apps")};
    if (page == u"shelf" || page == u"quota")
        return nonEmptyList(c.value(QStringLiteral("items"))) ? QStringList{page} : out;
    if (page == u"weather")
        return detail.value(QStringLiteral("unset")).toBool() || str(c, "value").isEmpty() ? out : QStringList{page};
    if (page == u"wireless")
        return nonEmptyList(detail.value(QStringLiteral("devices"))) ? QStringList{page} : out;
    if (page == u"tasks")
        return nonEmptyList(c.value(QStringLiteral("items"))) || nonEmptyList(detail.value(QStringLiteral("items")))
                   ? QStringList{page} : out;
    return {page}; // media, focus timer, reminders, mail / codes, the time island, stats: the card is the content
}

} // namespace

const QList<DaozaiPage> &daozaiPages() {
    // HX 应用 takes 岛仔's 工作台 slot, first in 岛仔's default page_order (daozai src/model.rs:575 [12,0,...])
    static const QList<DaozaiPage> p{
        {QStringLiteral("hx-apps"), QStringLiteral("HX 应用")},
        {QStringLiteral("music"), QStringLiteral("音乐")},
        {QStringLiteral("focus"), QStringLiteral("专注")},
        {QStringLiteral("health"), QStringLiteral("健康")},
        {QStringLiteral("shelf"), QStringLiteral("置物架"), false}, // off until turned on (设置 › 页面管理)
        {QStringLiteral("tasks"), QStringLiteral("待办")},
        {QStringLiteral("mail"), QStringLiteral("邮箱")},
        {QStringLiteral("quota"), QStringLiteral("AI 额度")},
        {QStringLiteral("calendar"), QStringLiteral("日程")},
        {QStringLiteral("weather"), QStringLiteral("天气")},
        {QStringLiteral("time-island"), QStringLiteral("时光岛")},
        {QStringLiteral("performance"), QStringLiteral("系统性能"), false},
        {QStringLiteral("wireless"), QStringLiteral("无线设备")},
    };
    return p;
}

QString pageOfCard(const QVariantMap &c) {
    const QString kind = str(c, "kind"), provider = str(c, "provider"), t = templateOf(c);
    // a notification banner is on screen for seconds and belongs to no page (else 邮箱 blinks in and out, #117)
    if (t == u"osd" || kind == u"banner")
        return {};
    // an HX app's cards feed HX 应用 (HX-IDM's progress card is a download, not a 专注 timer), HX-Top's stays on
    // 系统性能 (island.js daozaiIndex)
    const QString app = hxAppOf(c);
    if (!app.isEmpty() && app != u"top")
        return QStringLiteral("hx-apps");
    // a card's own kind first (wireless / bluetooth, todo), then its template or provider (island.js daozaiIndex)
    for (const auto &p : pageKinds())
        if (p.kinds.contains(kind))
            return QLatin1String(p.key);
    for (const auto &p : pageKinds())
        if (p.kinds.contains(t) || p.kinds.contains(provider))
            return QLatin1String(p.key);
    return {};
}

bool cardHasContent(const QString &page, const QVariantMap &card) { return contributions(card).contains(page); }

QSet<QString> contentPages(const QVariantList &cards) {
    QSet<QString> out;
    for (const QVariant &v : cards)
        for (const QString &p : contributions(v.toMap()))
            out.insert(p);
    return out;
}

bool pageEnabled(const QString &key, const QVariantMap &enabled) {
    for (const auto &p : daozaiPages())
        if (p.key == key) {
            const QVariant set = enabled.value(key);
            return set.isValid() ? set.toBool() : p.defaultOn;
        }
    return false;
}

QStringList pageOrder(const QStringList &order) {
    QStringList keys;
    const auto known = [](const QString &k) {
        for (const auto &p : daozaiPages())
            if (p.key == k)
                return true;
        return false;
    };
    for (const QString &k : order)
        if (known(k) && !keys.contains(k))
            keys << k;
    for (const auto &p : daozaiPages())
        if (!keys.contains(p.key))
            keys << p.key;
    return keys;
}

// every page that is on shows, with or without content (#174, UX audit P0): 待办 with no todo yet is where the first
// one is added, 天气 with no city is where the city is set. Content only decides between a page's own view and its
// empty state (hasContent); a page turned off in 页面管理 never shows
QStringList visiblePages(const QVariantList &cards, const QVariantMap &enabled, const QStringList &order) {
    Q_UNUSED(cards)
    QStringList out;
    for (const QString &k : pageOrder(order))
        if (pageEnabled(k, enabled))
            out << k;
    return out;
}

QString nearestVisible(const QString &key, const QStringList &visible, const QStringList &order) {
    if (visible.contains(key) || visible.isEmpty())
        return visible.isEmpty() ? QString() : key;
    const QStringList all = pageOrder(order);
    const int at = all.indexOf(key);
    if (at < 0)
        return visible.first();
    for (int d = 1; d < all.size(); ++d) {
        if (at + d < all.size() && visible.contains(all[at + d]))
            return all[at + d];
        if (at - d >= 0 && visible.contains(all[at - d]))
            return all[at - d];
    }
    return visible.first();
}

PageRegistry::PageRegistry(QObject *parent) : QObject(parent) {
    m_reread.setSingleShot(true);
    m_reread.setInterval(0);
    connect(&m_reread, &QTimer::timeout, this, &PageRegistry::readModel);
    recompute();
}

namespace {
bool readRole(const QByteArray &n) {
    return n == "id" || n == "kind" || n == "provider" || n == "value" || n == "detail" || n == "items";
}
} // namespace

void PageRegistry::setHub(QObject *hub) {
    if (m_model)
        disconnect(m_model, nullptr, this, nullptr);
    m_model = qobject_cast<QAbstractItemModel *>(hub);
    if (m_model) {
        const auto reread = [this] { readModel(); };
        connect(m_model, &QAbstractItemModel::modelReset, this, reread);
        connect(m_model, &QAbstractItemModel::rowsInserted, this, reread);
        connect(m_model, &QAbstractItemModel::rowsRemoved, this, reread);
        connect(m_model, &QAbstractItemModel::rowsMoved, this, reread);
        connect(m_model, &QAbstractItemModel::layoutChanged, this, reread);
        m_readRoles.clear();
        const QHash<int, QByteArray> names = m_model->roleNames();
        for (auto it = names.cbegin(); it != names.cend(); ++it)
            if (readRole(it.value()))
                m_readRoles.insert(it.key());
        // rows changing in place: only the roles the pages are decided by, coalesced (a BT scan or the music level
        // updates rows many times a second)
        connect(m_model, &QAbstractItemModel::dataChanged, this, [this](const QModelIndex &, const QModelIndex &, const QList<int> &roles) {
            if (!roles.isEmpty() && std::none_of(roles.cbegin(), roles.cend(), [this](int r) { return m_readRoles.contains(r); }))
                return;
            m_reread.start();
        });
    }
    if (hub) { // the fixture hub has neither property: every page on, 岛仔's order
        island::hub::onProperty(hub, "pagesEnabled", this, [this](const QVariant &v) { setEnabled(v.toMap()); });
        island::hub::onProperty(hub, "pagesOrder", this, [this](const QVariant &v) { setOrder(v.toStringList()); });
    }
    readModel();
}

void PageRegistry::readModel() {
    m_reread.stop();
    if (!m_model)
        return;
    ++m_reads;
    const QHash<int, QByteArray> roles = m_model->roleNames();
    QVariantList cards;
    for (int r = 0; r < m_model->rowCount(); ++r) {
        const QModelIndex i = m_model->index(r, 0);
        QVariantMap c;
        for (auto it = roles.cbegin(); it != roles.cend(); ++it) {
            const QByteArray &n = it.value();
            if (readRole(n))
                c.insert(QString::fromLatin1(n), m_model->data(i, it.key()));
        }
        cards << c;
    }
    setCards(cards);
}

void PageRegistry::setCards(const QVariantList &cards) {
    m_cards = cards;
    recompute();
}

void PageRegistry::setEnabled(const QVariantMap &enabled) {
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    recompute();
    emit pagesChanged();
}

void PageRegistry::setOrder(const QStringList &order) {
    if (order == m_order)
        return;
    m_order = order;
    recompute();
    emit pagesChanged();
}

QStringList PageRegistry::contentPageList() const {
    QStringList out;
    for (const QString &k : pageOrder(m_order))
        if (m_content.contains(k))
            out << k;
    return out;
}

QVariantList PageRegistry::pages() const {
    QVariantList out;
    for (const QString &k : pageOrder(m_order)) {
        QString name;
        for (const auto &p : daozaiPages())
            if (p.key == k)
                name = p.name;
        out << QVariantMap{{QStringLiteral("key"), k},
                           {QStringLiteral("name"), name},
                           {QStringLiteral("enabled"), pageEnabled(k, m_enabled)},
                           {QStringLiteral("hasContent"), m_content.contains(k)},
                           {QStringLiteral("visible"), m_visible.contains(k)}};
    }
    return out;
}

QString PageRegistry::nearestVisible(const QString &key) const { return island::nearestVisible(key, m_visible, m_order); }

void PageRegistry::recompute() {
    const QSet<QString> content = island::contentPages(m_cards);
    const QStringList visible = island::visiblePages(m_cards, m_enabled, m_order);
    const bool contentMoved = content != m_content;
    const bool visibleMoved = visible != m_visible;
    m_content = content;
    m_visible = visible;
    if (contentMoved)
        emit contentChanged();
    if (visibleMoved)
        emit visiblePagesChanged();
    if (contentMoved || visibleMoved)
        emit pagesChanged();
}

} // namespace island
