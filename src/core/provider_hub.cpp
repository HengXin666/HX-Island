// ProviderHub: sorted merge of provider cards with row-level diffs, never a model reset
#include "provider_hub.h"

#include <algorithm>

#include "config.h"

namespace island {

namespace {

QList<int> changedRoles(const Card &a, const Card &b) {
    using R = ProviderHub::Role;
    QList<int> roles;
    auto check = [&](bool differs, R r) {
        if (differs)
            roles.append(r);
    };
    check(a.provider != b.provider, R::ProviderRole);
    check(a.kind != b.kind, R::KindRole);
    check(a.title != b.title, R::TitleRole);
    check(a.subtitle != b.subtitle, R::SubtitleRole);
    check(a.icon != b.icon, R::IconRole);
    check(a.value != b.value, R::ValueRole);
    check(a.progress != b.progress, R::ProgressRole);
    check(a.active != b.active, R::ActiveRole);
    check(a.urgency != b.urgency, R::UrgencyRole);
    check(a.level != b.level, R::LevelRole);
    check(a.actions != b.actions, R::ActionsRole);
    check(a.openApp != b.openApp, R::OpenAppRole);
    check(a.updatedAt != b.updatedAt, R::UpdatedAtRole);
    check(a.positionMs != b.positionMs, R::PositionMsRole);
    check(a.durationMs != b.durationMs, R::DurationMsRole);
    check(a.rate != b.rate, R::RateRole);
    check(a.positionAt != b.positionAt, R::PositionAtRole);
    check(a.input != b.input, R::InputRole);
    check(a.app != b.app, R::AppRole);
    check(a.pid != b.pid, R::PidRole);
    check(a.requester != b.requester, R::RequesterRole);
    check(a.detail != b.detail, R::DetailRole);
    check(a.items != b.items, R::ItemsRole);
    return roles;
}

} // namespace

ProviderHub::ProviderHub(QObject *parent) : QAbstractListModel(parent), m_compact(Config::defaultCompact()) {}

void ProviderHub::setActiveOutput(const QString &name) {
    if (m_activeOutput == name)
        return;
    m_activeOutput = name;
    emit activeOutputChanged();
}

void ProviderHub::setFrontApps(const QVariantList &apps) {
    if (m_frontApps == apps)
        return;
    m_frontApps = apps;
    emit frontAppsChanged();
}

void ProviderHub::setFullscreenOutputs(const QStringList &names) {
    if (m_fullscreenOutputs == names)
        return;
    m_fullscreenOutputs = names;
    emit fullscreenOutputsChanged();
}

void ProviderHub::setCompact(const QStringList &kinds) {
    if (m_compact == kinds)
        return;
    m_compact = kinds;
    emit compactChanged();
}

void ProviderHub::addProvider(Provider *p, int order) {
    if (!p)
        return;
    if (!p->parent())
        p->setParent(this);
    m_providers.append({p, order});
    connect(p, &Provider::cardsChanged, this, &ProviderHub::rebuild);
    connect(p, &Provider::levelChanged, this, &ProviderHub::onLevel);
    connect(p, &QObject::destroyed, this, &ProviderHub::rebuild, Qt::QueuedConnection);
    if (m_expanded)
        p->setExpanded(true);
    rebuild();
}

void ProviderHub::removeProvider(Provider *p) {
    if (!p)
        return;
    for (qsizetype i = 0; i < m_providers.size(); ++i)
        if (m_providers.at(i).provider == p)
            m_providers.removeAt(i--);
    disconnect(p, nullptr, this, nullptr);
    delete p;
    rebuild();
}

void ProviderHub::setProviderOrder(Provider *p, int order) {
    bool moved = false;
    for (auto &e : m_providers)
        if (e.provider == p && e.order != order) {
            e.order = order;
            moved = true;
        }
    if (moved)
        rebuild();
}

void ProviderHub::setPagesEnabled(const QVariantMap &enabled) {
    if (m_pagesEnabled == enabled)
        return;
    m_pagesEnabled = enabled;
    emit pagesEnabledChanged();
}

void ProviderHub::setPagesOrder(const QStringList &order) {
    if (m_pagesOrder == order)
        return;
    m_pagesOrder = order;
    emit pagesOrderChanged();
}

void ProviderHub::setIslandShape(const QString &shape) {
    const QString s = shape == QLatin1String("capsule") ? shape : QStringLiteral("notch");
    if (m_islandShape == s)
        return;
    m_islandShape = s;
    emit islandShapeChanged();
}

void ProviderHub::setGeneral(const QVariantMap &general) {
    if (m_general == general)
        return;
    m_general = general;
    emit generalChanged();
}

void ProviderHub::setPosition(const QVariantMap &position) {
    if (m_position == position)
        return;
    m_position = position;
    emit positionChanged();
}

void ProviderHub::setHoverSwitch(bool on) {
    if (m_hoverSwitch == on)
        return;
    m_hoverSwitch = on;
    emit hoverSwitchChanged();
}

QList<Provider *> ProviderHub::providers() const {
    QList<Provider *> out;
    for (const auto &e : m_providers)
        if (e.provider)
            out.append(e.provider);
    return out;
}

Provider *ProviderHub::provider(const QString &id) const {
    for (const auto &e : m_providers)
        if (e.provider && e.provider->id() == id)
            return e.provider;
    return nullptr;
}

int ProviderHub::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(m_rows.size()); }

QVariant ProviderHub::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const Card &c = m_rows.at(index.row());
    switch (role) {
    case IdRole:
    case CardIdRole:
        return c.id;
    case ProviderRole:
        return c.provider;
    case KindRole:
        return c.kind;
    case Qt::DisplayRole:
    case TitleRole:
        return c.title;
    case SubtitleRole:
        return c.subtitle;
    case IconRole:
        return c.icon;
    case ValueRole:
        return c.value;
    case ProgressRole:
        return c.progress;
    case ActiveRole:
        return c.active;
    case UrgencyRole:
        return c.urgency;
    case LevelRole:
        return c.level;
    case ActionsRole:
        return c.toVariantMap().value(QStringLiteral("actions"));
    case OpenAppRole:
        return c.openApp;
    case UpdatedAtRole:
        return c.updatedAt;
    case PositionMsRole:
        return c.positionMs;
    case DurationMsRole:
        return c.durationMs;
    case RateRole:
        return c.rate;
    case PositionAtRole:
        return c.positionAt;
    case InputRole:
        return c.input;
    case AppRole:
        return c.app;
    case PidRole:
        return c.pid;
    case RequesterRole:
        return c.requester;
    case DetailRole:
        return c.detail;
    case ItemsRole:
        return c.items;
    default:
        return {};
    }
}

QHash<int, QByteArray> ProviderHub::roleNames() const {
    return {{IdRole, "id"},
            {CardIdRole, "cardId"},
            {ProviderRole, "provider"},
            {KindRole, "kind"},
            {TitleRole, "title"},
            {SubtitleRole, "subtitle"},
            {IconRole, "icon"},
            {ValueRole, "value"},
            {ProgressRole, "progress"},
            {ActiveRole, "active"},
            {UrgencyRole, "urgency"},
            {LevelRole, "level"},
            {ActionsRole, "actions"},
            {OpenAppRole, "openApp"},
            {UpdatedAtRole, "updatedAt"},
            {PositionMsRole, "positionMs"},
            {DurationMsRole, "durationMs"},
            {RateRole, "rate"},
            {PositionAtRole, "positionAt"},
            {InputRole, "input"},
            {AppRole, "app"},
            {PidRole, "pid"},
            {RequesterRole, "requester"},
            {DetailRole, "detail"},
            {ItemsRole, "items"}};
}

QVariantMap ProviderHub::top() const { return m_rows.isEmpty() ? QVariantMap{} : m_rows.first().toVariantMap(); }

double ProviderHub::topLevel() const { return m_rows.isEmpty() ? 0.0 : m_rows.first().level; }

QVariantMap ProviderHub::get(int row) const {
    return row >= 0 && row < m_rows.size() ? m_rows.at(row).toVariantMap() : QVariantMap{};
}

void ProviderHub::activate(const QString &cardId, const QString &actionId) {
    if (actionId.startsWith(QLatin1String("settings:"))) {
        emit settingsRequested(actionId.mid(9));
        return;
    }
    if (auto p = m_owner.value(cardId)) {
        p->activate(cardId, actionId);
        return;
    }
    if (Provider *p = provider(cardId.section(QLatin1Char('/'), 0, 0)))
        p->activate(cardId, actionId);
}

void ProviderHub::answer(const QString &cardId, const QString &text) {
    if (auto p = m_owner.value(cardId))
        p->answer(cardId, text);
}

void ProviderHub::openApp(const QString &cardId) {
    if (auto p = m_owner.value(cardId))
        p->openApp(cardId);
}

void ProviderHub::setExpanded(bool expanded) {
    if (m_expanded == expanded)
        return;
    m_expanded = expanded;
    for (auto *p : providers())
        p->setExpanded(expanded);
    emit expandedChanged();
}

QList<Card> ProviderHub::collectSorted() {
    struct Keyed {
        Card card;
        int order;
    };
    QList<Keyed> all;
    m_owner.clear();
    for (const auto &e : m_providers) {
        if (!e.provider)
            continue;
        for (const auto &c : e.provider->cards()) {
            all.append({c, e.order});
            if (!m_owner.contains(c.id))
                m_owner.insert(c.id, e.provider);
        }
    }
    std::stable_sort(all.begin(), all.end(), [](const Keyed &a, const Keyed &b) {
        if (a.card.urgency != b.card.urgency)
            return a.card.urgency > b.card.urgency;
        if (a.card.updatedAt != b.card.updatedAt)
            return a.card.updatedAt > b.card.updatedAt;
        if (a.order != b.order)
            return a.order < b.order;
        return a.card.id < b.card.id;
    });
    QList<Card> out;
    QSet<QString> seen;
    for (auto &k : all) {
        if (seen.contains(k.card.id))
            continue;
        seen.insert(k.card.id);
        out.append(std::move(k.card));
    }
    return out;
}

void ProviderHub::rebuild() {
    const Card oldTop = m_rows.isEmpty() ? Card{} : m_rows.first();
    const int oldCount = count();
    applyRows(collectSorted());
    const Card newTop = m_rows.isEmpty() ? Card{} : m_rows.first();
    if (count() != oldCount)
        emit countChanged();
    Card a = oldTop, b = newTop;
    a.level = b.level = 0;
    if (!(a == b))
        emit topChanged();
    if (oldTop.level != newTop.level || oldTop.id != newTop.id)
        emit topLevelChanged();
    emitInterrupts();
}

void ProviderHub::applyRows(const QList<Card> &next) {
    QSet<QString> wanted;
    for (const auto &c : next)
        wanted.insert(c.id);
    for (int i = int(m_rows.size()) - 1; i >= 0; --i) {
        if (wanted.contains(m_rows.at(i).id))
            continue;
        beginRemoveRows({}, i, i);
        m_rows.removeAt(i);
        endRemoveRows();
    }
    for (int i = 0; i < next.size(); ++i) {
        const Card &c = next.at(i);
        if (i < m_rows.size() && m_rows.at(i).id == c.id) {
            updateRow(i, c);
            continue;
        }
        int j = -1;
        for (int k = i + 1; k < m_rows.size(); ++k)
            if (m_rows.at(k).id == c.id) {
                j = k;
                break;
            }
        if (j >= 0) {
            beginMoveRows({}, j, j, {}, i);
            m_rows.move(j, i);
            endMoveRows();
            updateRow(i, c);
        } else {
            beginInsertRows({}, i, i);
            m_rows.insert(i, c);
            endInsertRows();
        }
    }
}

void ProviderHub::updateRow(int row, const Card &next) {
    const QList<int> roles = changedRoles(m_rows.at(row), next);
    if (roles.isEmpty())
        return;
    m_rows[row] = next;
    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx, roles);
}

void ProviderHub::onLevel(const QString &cardId, double level) {
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).id != cardId)
            continue;
        if (m_rows.at(i).level == level)
            return;
        m_rows[i].level = level;
        const QModelIndex idx = index(i);
        emit dataChanged(idx, idx, {LevelRole});
        if (i == 0)
            emit topLevelChanged();
        return;
    }
}

void ProviderHub::emitInterrupts() {
    QSet<QString> now;
    for (const auto &c : std::as_const(m_rows)) {
        if (c.urgency < 3)
            continue;
        now.insert(c.id);
        if (!m_interrupted.contains(c.id))
            emit interrupt(c.toVariantMap());
    }
    for (const QString &id : std::as_const(m_interrupted))
        if (!now.contains(id))
            emit interruptEnded(id);
    m_interrupted = now;
}

} // namespace island
