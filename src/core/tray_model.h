// TrayModel: the StatusNotifierItems the island hosts, as a list model for the tray drawer (QML: `tray`), plus the
// item menu that is open (dbusmenu layout as MenuPopup entries). Clicks go to a TrayBackend: TrayHost on the
// session bus, or the fixture backend in shots. Icons are served by the image provider "tray" (src/ui) through
// icon(): theme name (with the item's IconThemePath), else the best IconPixmap, else its app's icon; NeedsAttention
// uses the attention icon. An item none of whose icons draws has no iconSource and is drawn as its initial in a circle
// (`initial`), never as a placeholder glyph. Config `[tray] pinned` lists item Ids shown in the idle pill (`pinned`). See docs/tray.md
#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QImage>
#include <QStringList>
#include <QVariantList>

#include "tray_types.h"

namespace island {

class TrayBackend {
public:
    enum class Click { Primary, Secondary, Context };
    virtual ~TrayBackend() = default;
    virtual void click(const TrayItem &item, Click click, int x, int y) = 0;
    virtual void scroll(const TrayItem &item, int delta, const QString &orientation) = 0;
    // load the item's menu and answer with TrayModel::setMenu(key, layout)
    virtual void openMenu(const TrayItem &item) = 0;
    virtual void menuEvent(const TrayItem &item, int id) = 0;
    virtual void menuAboutToShow(const TrayItem &item, int id) = 0;
    virtual void menuClosed(const TrayItem &item) = 0;
};

class TrayModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QVariantList pinned READ pinned NOTIFY pinnedChanged)
    Q_PROPERTY(QVariantList menu READ menu NOTIFY menuChanged)
    Q_PROPERTY(QString menuKey READ menuKey NOTIFY menuChanged)
    Q_PROPERTY(bool hosting READ hosting NOTIFY hostingChanged)
public:
    enum Role { KeyRole = Qt::UserRole + 1, ItemIdRole, TitleRole, TooltipRole, StatusRole, AttentionRole,
                PassiveRole, IconSourceRole, LookRole, PinnedRole, HasMenuRole, NameRole, InitialRole };

    explicit TrayModel(QObject *parent = nullptr);
    void setBackend(TrayBackend *backend) { backend_ = backend; }
    Q_INVOKABLE void setPinnedIds(const QStringList &ids);
    void setHosting(bool on);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return int(items_.size()); }
    QVariantList pinned() const;
    QVariantList menu() const { return menu_; }
    QString menuKey() const { return menuKey_; }
    bool hosting() const { return hosting_; }
    const TrayItem *find(const QString &key) const;
    const QList<TrayItem> &items() const { return items_; }

    // backend side
    void upsert(TrayItem item); // by key; bumps revision, works out iconDraws
    void remove(const QString &key);
    void clear();
    void setMenu(const QString &key, const DbusMenuLayout &layout);

    // "<key>/<rev>" item icon, "theme/<name>", "menu/<id>/<rev>" (icon-data of the open menu); null when none
    QImage icon(const QString &spec, int size, qreal dpr = 1.0) const;

    Q_INVOKABLE void activate(const QString &key, int x, int y);
    Q_INVOKABLE void secondaryActivate(const QString &key, int x, int y);
    Q_INVOKABLE void contextMenu(const QString &key, int x, int y);
    Q_INVOKABLE void scroll(const QString &key, int delta, const QString &orientation);
    Q_INVOKABLE void menuEvent(int id);
    Q_INVOKABLE void menuAboutToShow(int id);
    Q_INVOKABLE void closeMenu();

signals:
    void countChanged();
    void pinnedChanged();
    void menuChanged();
    void hostingChanged();

private:
    int rowOf(const QString &key) const;
    QString iconSource(const TrayItem &item) const;
    QImage itemIcon(const TrayItem &item, int size, qreal dpr) const;
    void openMenu(const TrayItem &item);

    QList<TrayItem> items_;
    QStringList pinnedIds_;
    TrayBackend *backend_ = nullptr;
    QVariantList menu_;
    QString menuKey_;
    QHash<int, QByteArray> menuIcons_;
    int menuRevision_ = 0;
    bool hosting_ = false;
};

} // namespace island
