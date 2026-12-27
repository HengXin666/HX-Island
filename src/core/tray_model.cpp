// TrayModel (tray_model.h)
#include "tray_model.h"

#include <QFileInfo>
#include <QIcon>

#include "tray_parse.h"

namespace island {

namespace {

const QHash<int, QByteArray> kRoles = {
    {TrayModel::KeyRole, "key"},         {TrayModel::ItemIdRole, "itemId"},
    {TrayModel::TitleRole, "title"},     {TrayModel::TooltipRole, "tooltip"},
    {TrayModel::StatusRole, "status"},   {TrayModel::AttentionRole, "attention"},
    {TrayModel::PassiveRole, "passive"}, {TrayModel::IconSourceRole, "iconSource"},
    {TrayModel::LookRole, "look"},       {TrayModel::PinnedRole, "pinned"},
    {TrayModel::HasMenuRole, "hasMenu"},
};

// An item's IconThemePath joins the theme and fallback search paths once, so QIcon::fromTheme finds its icons
void addThemePath(const QString &path) {
    if (path.isEmpty())
        return;
    QStringList theme = QIcon::themeSearchPaths();
    if (!theme.contains(path)) {
        theme.prepend(path);
        QIcon::setThemeSearchPaths(theme);
    }
    QStringList fallback = QIcon::fallbackSearchPaths();
    if (!fallback.contains(path)) {
        fallback.prepend(path);
        QIcon::setFallbackSearchPaths(fallback);
    }
}

QImage fromIconName(const QString &name, const QString &themePath, int px) {
    if (name.isEmpty())
        return {};
    addThemePath(themePath);
    QIcon icon = QFileInfo(name).isAbsolute() ? QIcon(name) : QIcon::fromTheme(name);
    if (icon.isNull() && !themePath.isEmpty()) {
        for (const char *ext : {".png", ".svg", ".xpm"}) {
            const QString f = themePath + QLatin1Char('/') + name + QLatin1String(ext);
            if (QFileInfo::exists(f)) {
                icon = QIcon(f);
                break;
            }
        }
    }
    return icon.isNull() ? QImage() : icon.pixmap(px, px).toImage();
}

} // namespace

TrayModel::TrayModel(QObject *parent) : QAbstractListModel(parent) {}

void TrayModel::setPinnedIds(const QStringList &ids) {
    pinnedIds_ = ids;
    if (!items_.isEmpty())
        emit dataChanged(index(0), index(count() - 1), {PinnedRole});
    emit pinnedChanged();
}

void TrayModel::setHosting(bool on) {
    if (hosting_ == on)
        return;
    hosting_ = on;
    emit hostingChanged();
}

int TrayModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : count();
}

QHash<int, QByteArray> TrayModel::roleNames() const {
    return kRoles;
}

QString TrayModel::iconSource(const TrayItem &item) const {
    const bool any = !item.iconName.isEmpty() || !item.iconPixmap.isEmpty() || !item.attentionIconName.isEmpty() ||
                     !item.attentionPixmap.isEmpty();
    if (!any)
        return {};
    return QStringLiteral("image://tray/%1/%2").arg(item.key).arg(item.revision);
}

QVariant TrayModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= count())
        return {};
    const TrayItem &it = items_.at(index.row());
    switch (role) {
    case KeyRole: return it.key;
    case ItemIdRole: return it.id;
    case TitleRole: return it.title.isEmpty() ? it.id : it.title;
    case TooltipRole: return it.tooltip.isEmpty() ? (it.title.isEmpty() ? it.id : it.title) : it.tooltip;
    case StatusRole: return it.status;
    case AttentionRole: return it.attention();
    case PassiveRole: return it.status == QLatin1String("Passive");
    case IconSourceRole: return iconSource(it);
    case LookRole: return it.look;
    case PinnedRole: return pinnedIds_.contains(it.id);
    case HasMenuRole: return !it.menuPath.isEmpty();
    default: return {};
    }
}

QVariantList TrayModel::pinned() const {
    QVariantList out;
    for (const QString &id : pinnedIds_) {
        for (const TrayItem &it : items_) {
            if (it.id != id)
                continue;
            out.append(QVariantMap{{QStringLiteral("key"), it.key}, {QStringLiteral("title"), it.title},
                                   {QStringLiteral("iconSource"), iconSource(it)}, {QStringLiteral("look"), it.look},
                                   {QStringLiteral("attention"), it.attention()}});
            break;
        }
    }
    return out;
}

int TrayModel::rowOf(const QString &key) const {
    for (int i = 0; i < items_.size(); ++i)
        if (items_.at(i).key == key)
            return i;
    return -1;
}

const TrayItem *TrayModel::find(const QString &key) const {
    const int r = rowOf(key);
    return r < 0 ? nullptr : &items_.at(r);
}

void TrayModel::upsert(TrayItem item) {
    const int r = rowOf(item.key);
    const bool pinnedBefore = r >= 0 && pinnedIds_.contains(items_.at(r).id);
    if (r >= 0) {
        item.revision = items_.at(r).revision + 1;
        items_[r] = std::move(item);
        emit dataChanged(index(r), index(r));
    } else {
        beginInsertRows({}, count(), count());
        items_.append(std::move(item));
        endInsertRows();
        emit countChanged();
    }
    const TrayItem &now = items_.at(r >= 0 ? r : count() - 1);
    if (pinnedBefore || pinnedIds_.contains(now.id))
        emit pinnedChanged();
}

void TrayModel::remove(const QString &key) {
    const int r = rowOf(key);
    if (r < 0)
        return;
    const bool pinned = pinnedIds_.contains(items_.at(r).id);
    beginRemoveRows({}, r, r);
    items_.removeAt(r);
    endRemoveRows();
    emit countChanged();
    if (pinned)
        emit pinnedChanged();
    if (menuKey_ == key) {
        menu_.clear();
        menuKey_.clear();
        emit menuChanged();
    }
}

void TrayModel::clear() {
    if (items_.isEmpty())
        return;
    beginResetModel(); // only when the watcher goes away: every item is gone at once
    items_.clear();
    endResetModel();
    emit countChanged();
    emit pinnedChanged();
    closeMenu();
}

void TrayModel::setMenu(const QString &key, const DbusMenuLayout &layout) {
    if (!find(key))
        return;
    ++menuRevision_;
    menuIcons_.clear();
    const auto iconFor = [this](int id, const QVariantMap &p) -> QString {
        const QByteArray data = p.value(QStringLiteral("icon-data")).toByteArray();
        if (!data.isEmpty()) {
            menuIcons_.insert(id, data);
            return QStringLiteral("image://tray/menu/%1/%2").arg(id).arg(menuRevision_);
        }
        const QString name = p.value(QStringLiteral("icon-name")).toString();
        return name.isEmpty() ? QString() : QStringLiteral("image://tray/theme/") + name;
    };
    menu_ = tray::menuEntries(layout, iconFor);
    menuKey_ = key;
    emit menuChanged();
}

QImage TrayModel::itemIcon(const TrayItem &item, int size, qreal dpr) const {
    const int px = qMax(1, qRound(size * dpr));
    const bool att = item.attention();
    for (const QString &name : {att ? item.attentionIconName : QString(), item.iconName}) {
        const QImage img = fromIconName(name, item.iconThemePath, px);
        if (!img.isNull())
            return img;
    }
    for (const SniPixmapList *list : {att ? &item.attentionPixmap : nullptr, &item.iconPixmap}) {
        if (!list)
            continue;
        if (const SniPixmap *p = tray::bestPixmap(*list, px)) {
            const QImage img = tray::pixmapToImage(*p);
            return img.width() == px ? img : img.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
    }
    return {};
}

QImage TrayModel::icon(const QString &spec, int size, qreal dpr) const {
    const QStringList parts = spec.split(QLatin1Char('/'));
    if (parts.value(0) == QLatin1String("theme"))
        return fromIconName(spec.mid(6), {}, qMax(1, qRound(size * dpr)));
    if (parts.value(0) == QLatin1String("menu")) {
        QImage img;
        img.loadFromData(menuIcons_.value(parts.value(1).toInt()));
        return img;
    }
    const TrayItem *it = find(parts.value(0));
    return it ? itemIcon(*it, size, dpr) : QImage();
}

void TrayModel::openMenu(const TrayItem &item) {
    if (!backend_)
        return;
    if (item.menuPath.isEmpty()) {
        backend_->click(item, TrayBackend::Click::Context, 0, 0); // the app draws its own menu
        return;
    }
    backend_->openMenu(item);
}

void TrayModel::activate(const QString &key, int x, int y) {
    const TrayItem *it = find(key);
    if (!it || !backend_)
        return;
    if (it->itemIsMenu)
        openMenu(*it);
    else
        backend_->click(*it, TrayBackend::Click::Primary, x, y);
}

void TrayModel::secondaryActivate(const QString &key, int x, int y) {
    if (const TrayItem *it = find(key); it && backend_)
        backend_->click(*it, TrayBackend::Click::Secondary, x, y);
}

void TrayModel::contextMenu(const QString &key, int x, int y) {
    const TrayItem *it = find(key);
    if (!it || !backend_)
        return;
    if (it->menuPath.isEmpty())
        backend_->click(*it, TrayBackend::Click::Context, x, y);
    else
        backend_->openMenu(*it);
}

void TrayModel::scroll(const QString &key, int delta, const QString &orientation) {
    if (const TrayItem *it = find(key); it && backend_ && delta != 0)
        backend_->scroll(*it, delta, orientation);
}

void TrayModel::menuEvent(int id) {
    if (const TrayItem *it = find(menuKey_); it && backend_)
        backend_->menuEvent(*it, id);
}

void TrayModel::menuAboutToShow(int id) {
    if (const TrayItem *it = find(menuKey_); it && backend_)
        backend_->menuAboutToShow(*it, id);
}

void TrayModel::closeMenu() {
    if (menuKey_.isEmpty())
        return;
    if (const TrayItem *it = find(menuKey_); it && backend_)
        backend_->menuClosed(*it);
    menu_.clear();
    menuKey_.clear();
    menuIcons_.clear();
    emit menuChanged();
}

} // namespace island
