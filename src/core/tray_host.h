// TrayHost: makes the island a StatusNotifierHost on the session bus. Registers org.kde.StatusNotifierHost-<pid>
// with the watcher Plasma's kded already runs (org.kde.StatusNotifierWatcher), reads RegisteredStatusNotifierItems,
// follows StatusNotifierItemRegistered / Unregistered and the watcher's own restarts, and reads each item with one
// async GetAll, again only after one of its New* signals (coalesced 50 ms). No timer runs while nothing changes.
// Ghosts never stay: an item goes when its bus name loses its owner (NameOwnerChanged, per owner, since the
// watcher does not always say Unregistered), when GetAll says it is gone (tray::dropOnError), and when the same
// process registers the same Id again (tray::staleDuplicates keeps the newest).
// It is the TrayBackend of a TrayModel: Activate / SecondaryActivate / ContextMenu / Scroll, and the open item's
// dbusmenu through TrayMenuClient. See docs/tray.md
#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>

#include "app_lookup.h"
#include "tray_model.h"

class QDBusServiceWatcher;

namespace island {

class TrayMenuClient;
class TrayItemWatch;

class TrayHost : public QObject, public TrayBackend {
    Q_OBJECT
public:
    explicit TrayHost(TrayModel *model, QObject *parent = nullptr);
    ~TrayHost() override;
    void start();

    void click(const TrayItem &item, Click click, int x, int y) override;
    void scroll(const TrayItem &item, int delta, const QString &orientation) override;
    void openMenu(const TrayItem &item) override;
    void menuEvent(const TrayItem &item, int id) override;
    void menuAboutToShow(const TrayItem &item, int id) override;
    void menuClosed(const TrayItem &item) override;

    // called by TrayItemWatch
    void fetch(const QString &address);

private slots:
    void onItemRegistered(const QString &address);
    void onItemUnregistered(const QString &address);
    void onWatcherUp();
    void onWatcherDown();

private:
    struct Entry {
        QString key;
        QString service;
        int order = 0;      // registration order, for dedupe
        bool read = false;  // a GetAll answered once
        qint64 pid = 0;
    };
    void registerHost();
    void addItem(const QString &address);
    void removeItem(const QString &address, const char *why);
    void onOwnerGone(const QString &service);
    void dedupe();
    void lookUpApp(const QString &address, const QString &service, const QString &itemId);

    TrayModel *model_;
    QString hostName_;
    QDBusServiceWatcher *watcher_ = nullptr;
    QDBusServiceWatcher *owners_ = nullptr; // the bus names of the registered items
    QHash<QString, Entry> entries_;          // address -> entry
    QHash<QString, TrayItemWatch *> watches_;
    QHash<QString, AppInfo> apps_; // address -> the app of the process that owns the item, looked up once
    QPointer<TrayMenuClient> menu_;
    int nextKey_ = 1;
};

} // namespace island
