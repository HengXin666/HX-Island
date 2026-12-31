// TrayModel (tray_model.h)
#include "tray_model.h"

#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QPainter>
#include <QSettings>
#include <QStandardPaths>

#include "tray_parse.h"

namespace island {

namespace {

const QHash<int, QByteArray> kRoles = {
    {TrayModel::KeyRole, "key"},         {TrayModel::ItemIdRole, "itemId"},
    {TrayModel::TitleRole, "title"},     {TrayModel::TooltipRole, "tooltip"},
    {TrayModel::StatusRole, "status"},   {TrayModel::AttentionRole, "attention"},
    {TrayModel::PassiveRole, "passive"}, {TrayModel::IconSourceRole, "iconSource"},
    {TrayModel::LookRole, "look"},       {TrayModel::PinnedRole, "pinned"},
    {TrayModel::HasMenuRole, "hasMenu"}, {TrayModel::NameRole, "name"},
    {TrayModel::InitialRole, "initial"},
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

bool themeInstalled(const QString &name) {
    for (const QString &dir : QIcon::themeSearchPaths())
        if (QFileInfo::exists(dir + QLatin1Char('/') + name + QStringLiteral("/index.theme")))
            return true;
    return false;
}

// Without a platform theme (the systemd unit starts the island outside plasmashell's environment: no
// QT_QPA_PLATFORMTHEME, no KDE theme plugin) QIcon::themeName() is "hicolor" or empty, where none of Breeze's tray
// icons (network, volume, kdeconnect, fcitx...) exist: every IconName-only item came out blank. Use the icon theme
// Plasma is set to (kdeglobals [Icons] Theme, default breeze) and its dark variant, since the island is black
void ensureIconTheme() {
    static bool done = false;
    if (done)
        return;
    done = true;
    const QString current = QIcon::themeName();
    if (!current.isEmpty() && current != QLatin1String("hicolor"))
        return;
    QString theme = QStringLiteral("breeze");
    const QString kdeglobals = QStandardPaths::locate(QStandardPaths::GenericConfigLocation, QStringLiteral("kdeglobals"));
    if (!kdeglobals.isEmpty())
        theme = QSettings(kdeglobals, QSettings::IniFormat).value(QStringLiteral("Icons/Theme"), theme).toString();
    if (!theme.endsWith(QLatin1String("-dark")) && themeInstalled(theme + QStringLiteral("-dark")))
        theme += QStringLiteral("-dark");
    if (!themeInstalled(theme))
        return;
    QIcon::setThemeName(theme);
    if (QIcon::fallbackThemeName().isEmpty() || QIcon::fallbackThemeName() == QLatin1String("hicolor"))
        QIcon::setFallbackThemeName(QStringLiteral("breeze"));
    qInfo("[tray] icon theme %s (was \"%s\")", qPrintable(theme), qPrintable(current));
}

bool symbolicName(const QString &name) {
    return name.endsWith(QLatin1String("-symbolic")) || name.endsWith(QLatin1String("-panel"));
}

// QIcon::pixmap(QSize) multiplies by the app's devicePixelRatio in Qt 6: ask for device pixels at ratio 1, so the
// image is exactly px wide instead of 2px (4x the memory, and a second downscale in the scene graph)
QImage iconImage(const QIcon &icon, int px) {
    QImage img = icon.pixmap(QSize(px, px), 1.0).toImage();
    img.setDevicePixelRatio(1.0);
    return img;
}

QImage fromIconName(const QString &name, const QString &themePath, int px) {
    if (name.isEmpty())
        return {};
    ensureIconTheme();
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
    if (icon.isNull())
        return {};
    return tray::forBlackBackground(iconImage(icon, px), symbolicName(name));
}

QImage fromPixmaps(const SniPixmapList &list, int px) {
    const SniPixmap *p = tray::bestPixmap(list, px);
    if (!p)
        return {};
    QImage img = tray::pixmapToImage(*p);
    if (img.width() != px && img.height() != px)
        img = img.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return tray::forBlackBackground(img, false);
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
    if (!item.iconDraws)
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
    case NameRole: return it.name();
    case TooltipRole: return it.hoverText();
    case StatusRole: return it.status;
    case AttentionRole: return it.attention();
    case PassiveRole: return it.status == QLatin1String("Passive");
    case IconSourceRole: return iconSource(it);
    case LookRole: return it.look;
    case PinnedRole: return pinnedIds_.contains(it.id);
    case HasMenuRole: return !it.menuPath.isEmpty();
    case InitialRole: return it.initial();
    default: return {};
    }
}

QVariantList TrayModel::pinned() const {
    QVariantList out;
    for (const QString &id : pinnedIds_) {
        for (const TrayItem &it : items_) {
            if (it.id != id)
                continue;
            out.append(QVariantMap{{QStringLiteral("key"), it.key}, {QStringLiteral("title"), it.name()},
                                   {QStringLiteral("iconSource"), iconSource(it)}, {QStringLiteral("look"), it.look},
                                   {QStringLiteral("initial"), it.initial()},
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
    // an icon that names a theme icon not installed, or pixmaps of the wrong size, draw nothing: drawn as the initial
    item.iconDraws = item.look.isEmpty() && !itemIcon(item, 22, 1.0).isNull();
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
    // NeedsAttention: the attention icon (name, then pixmap) first; then the normal name, then the normal pixmap
    QImage img;
    if (att) {
        img = fromIconName(item.attentionIconName, item.iconThemePath, px);
        if (img.isNull())
            img = fromPixmaps(item.attentionPixmap, px);
    }
    if (img.isNull())
        img = fromIconName(item.iconName, item.iconThemePath, px);
    if (img.isNull())
        img = fromPixmaps(item.iconPixmap, px);
    if (img.isNull()) // nothing of its own draws: its app's icon
        img = fromIconName(item.appIcon, {}, px);
    if (img.isNull())
        return {};
    // the overlay (an unread count, a status badge) over the bottom-right quarter, as Plasma draws it
    QImage overlay = fromIconName(item.overlayIconName, item.iconThemePath, px / 2);
    if (overlay.isNull())
        overlay = fromPixmaps(item.overlayPixmap, px / 2);
    if (!overlay.isNull()) {
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        QPainter p(&img);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(QRect(img.width() - px / 2, img.height() - px / 2, px / 2, px / 2), overlay);
    }
    return img;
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
