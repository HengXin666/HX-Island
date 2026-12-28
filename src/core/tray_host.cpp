// TrayHost (tray_host.h)
#include "tray_host.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QTimer>

#include <utility>

#include "tray_dbus_types.h"
#include "tray_menu.h"
#include "tray_parse.h"

namespace island {

namespace {
const QString kWatcher = QStringLiteral("org.kde.StatusNotifierWatcher");
const QString kWatcherPath = QStringLiteral("/StatusNotifierWatcher");
const QString kItemIface = QStringLiteral("org.kde.StatusNotifierItem");
} // namespace

// One registered item: its New* signals restart a 50 ms single-shot that re-reads GetAll
class TrayItemWatch : public QObject {
    Q_OBJECT
public:
    TrayItemWatch(TrayHost *host, QString address, const QString &service, const QString &path)
        : QObject(host), host_(host), address_(std::move(address)) {
        timer_.setSingleShot(true);
        timer_.setInterval(50);
        connect(&timer_, &QTimer::timeout, this, [this] { host_->fetch(address_); });
        auto bus = QDBusConnection::sessionBus();
        for (const char *sig : {"NewTitle", "NewIcon", "NewAttentionIcon", "NewOverlayIcon", "NewToolTip", "NewMenu"})
            bus.connect(service, path, kItemIface, QLatin1String(sig), this, SLOT(onChanged()));
        bus.connect(service, path, kItemIface, QStringLiteral("NewStatus"), this, SLOT(onStatus(QString)));
    }
public slots:
    void onChanged() { timer_.start(); }
    void onStatus(const QString &) { timer_.start(); }

private:
    TrayHost *host_;
    QString address_;
    QTimer timer_;
};

TrayHost::TrayHost(TrayModel *model, QObject *parent) : QObject(parent), model_(model) {
    tray::registerDbusTypes();
    model_->setBackend(this);
    hostName_ = QStringLiteral("org.kde.StatusNotifierHost-%1").arg(QCoreApplication::applicationPid());
}

TrayHost::~TrayHost() {
    model_->setBackend(nullptr);
    QDBusConnection::sessionBus().unregisterService(hostName_);
}

void TrayHost::start() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qWarning("[tray] no session bus: tray drawer stays empty");
        return;
    }
    watcher_ = new QDBusServiceWatcher(kWatcher, bus,
                                       QDBusServiceWatcher::WatchForRegistration | QDBusServiceWatcher::WatchForUnregistration,
                                       this);
    connect(watcher_, &QDBusServiceWatcher::serviceRegistered, this, &TrayHost::onWatcherUp);
    connect(watcher_, &QDBusServiceWatcher::serviceUnregistered, this, &TrayHost::onWatcherDown);
    owners_ = new QDBusServiceWatcher(this);
    owners_->setConnection(bus);
    owners_->setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(owners_, &QDBusServiceWatcher::serviceUnregistered, this, &TrayHost::onOwnerGone);
    bus.connect(kWatcher, kWatcherPath, kWatcher, QStringLiteral("StatusNotifierItemRegistered"), this,
                SLOT(onItemRegistered(QString)));
    bus.connect(kWatcher, kWatcherPath, kWatcher, QStringLiteral("StatusNotifierItemUnregistered"), this,
                SLOT(onItemUnregistered(QString)));
    if (!bus.registerService(hostName_))
        qWarning("[tray] cannot own %s", qPrintable(hostName_));
    if (bus.interface()->isServiceRegistered(kWatcher))
        onWatcherUp();
    else
        qInfo("[tray] no %s yet (Plasma's kded runs it); waiting", qPrintable(kWatcher));
}

void TrayHost::registerHost() {
    QDBusMessage m = QDBusMessage::createMethodCall(kWatcher, kWatcherPath, kWatcher,
                                                    QStringLiteral("RegisterStatusNotifierHost"));
    m << hostName_;
    QDBusConnection::sessionBus().call(m, QDBus::NoBlock);
}

void TrayHost::onWatcherUp() {
    registerHost();
    model_->setHosting(true);
    QDBusMessage m = QDBusMessage::createMethodCall(kWatcher, kWatcherPath, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("Get"));
    m << kWatcher << QStringLiteral("RegisteredStatusNotifierItems");
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, 3000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusMessage r = w->reply();
        if (r.type() != QDBusMessage::ReplyMessage || r.arguments().isEmpty())
            return;
        const QStringList items = r.arguments().first().value<QDBusVariant>().variant().toStringList();
        qInfo("[tray] host %s, %d items", qPrintable(hostName_), int(items.size()));
        for (const QString &a : entries_.keys()) // a restarted watcher no longer lists what died meanwhile
            if (!items.contains(a))
                removeItem(a, "not listed by the watcher");
        for (const QString &a : items)
            addItem(a);
    });
}

void TrayHost::onWatcherDown() {
    qInfo("[tray] watcher gone");
    qDeleteAll(watches_);
    watches_.clear();
    for (const Entry &e : std::as_const(entries_))
        owners_->removeWatchedService(e.service);
    entries_.clear();
    apps_.clear();
    model_->clear();
    model_->setHosting(false);
}

void TrayHost::onItemRegistered(const QString &address) {
    addItem(address);
}

void TrayHost::onItemUnregistered(const QString &address) {
    removeItem(address, "unregistered");
}

void TrayHost::addItem(const QString &address) {
    if (address.isEmpty() || entries_.contains(address))
        return;
    const auto [service, path] = tray::splitAddress(address);
    Entry e;
    e.order = nextKey_++;
    e.key = QStringLiteral("t%1").arg(e.order);
    e.service = service;
    entries_.insert(address, e);
    owners_->addWatchedService(service); // the owner going away removes the item, whatever the watcher says
    watches_.insert(address, new TrayItemWatch(this, address, service, path));
    fetch(address);
}

void TrayHost::removeItem(const QString &address, const char *why) {
    const auto it = entries_.constFind(address);
    if (it == entries_.constEnd())
        return;
    const Entry e = *it;
    entries_.erase(it);
    delete watches_.take(address);
    apps_.remove(address);
    bool used = false;
    for (const Entry &o : std::as_const(entries_))
        used = used || o.service == e.service;
    if (!used)
        owners_->removeWatchedService(e.service);
    qInfo("[tray] drop %s (%s)", qPrintable(address), why);
    model_->remove(e.key);
}

void TrayHost::onOwnerGone(const QString &service) {
    for (const QString &a : entries_.keys())
        if (entries_.value(a).service == service)
            removeItem(a, "its owner left the bus");
}

void TrayHost::dedupe() {
    QList<tray::ItemOwner> owners;
    QHash<QString, QString> addressOf; // key -> address
    for (auto it = entries_.cbegin(); it != entries_.cend(); ++it) {
        const TrayItem *item = model_->find(it->key);
        owners.append({it->key, it->pid, item ? item->id : QString(), it->order});
        addressOf.insert(it->key, it.key());
    }
    for (const QString &key : tray::staleDuplicates(owners))
        removeItem(addressOf.value(key), "the same process registered the same Id again");
}

void TrayHost::fetch(const QString &address) {
    const QString key = entries_.value(address).key;
    if (key.isEmpty())
        return;
    const auto [service, path] = tray::splitAddress(address);
    QDBusMessage m = QDBusMessage::createMethodCall(service, path, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("GetAll"));
    m << kItemIface;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, 3000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, address, key, service, path](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusMessage r = w->reply();
        const auto entry = entries_.find(address);
        if (entry == entries_.end() || entry->key != key)
            return;
        if (r.type() != QDBusMessage::ReplyMessage || r.arguments().isEmpty()) {
            // a ghost the watcher still lists (its owner died, or the path holds no item) goes; a slow app stays
            if (tray::dropOnError(r.errorName(), entry->read))
                removeItem(address, qPrintable(QStringLiteral("GetAll: %1").arg(r.errorName())));
            return;
        }
        entry->read = true;
        QVariantMap raw;
        r.arguments().first().value<QDBusArgument>() >> raw;
        TrayItem item = model_->find(key) ? *model_->find(key) : TrayItem{};
        item.key = key;
        item.address = address;
        item.service = service;
        item.path = path;
        item.pid = entry->pid;
        tray::applyProperties(item, tray::normalizeItemProps(raw));
        const bool known = apps_.contains(address);
        if (known) {
            const AppInfo &app = apps_[address];
            item.appName = app.name;
            item.appIcon = app.icon;
            item.program = app.program;
        }
        const QString id = item.id;
        model_->upsert(std::move(item));
        if (!known)
            lookUpApp(address, service, id);
        dedupe();
    });
}

// the item's owner process -> its desktop entry (name, icon), so an item without a title or a drawable icon still
// says what it is; and its pid, for dedupe
void TrayHost::lookUpApp(const QString &address, const QString &service, const QString &itemId) {
    apps_.insert(address, {}); // once per item, even when the bus does not answer
    QDBusConnection bus = QDBusConnection::sessionBus();
    auto *w = new QDBusPendingCallWatcher(bus.interface()->asyncCall(QStringLiteral("GetConnectionUnixProcessID"), service), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, address, itemId](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<uint> reply = *call;
        if (reply.isError() || !apps_.contains(address) || !entries_.contains(address))
            return;
        const qint64 pid = reply.value();
        const AppInfo app = appForProcess(pid, itemId);
        apps_.insert(address, app);
        entries_[address].pid = pid;
        if (const TrayItem *found = model_->find(entries_.value(address).key)) {
            TrayItem item = *found;
            item.appName = app.name;
            item.appIcon = app.icon;
            item.program = app.program;
            item.pid = pid;
            model_->upsert(std::move(item));
        }
        dedupe();
    });
}

void TrayHost::click(const TrayItem &item, Click click, int x, int y) {
    const QString method = click == Click::Primary     ? QStringLiteral("Activate")
                           : click == Click::Secondary ? QStringLiteral("SecondaryActivate")
                                                       : QStringLiteral("ContextMenu");
    QDBusMessage m = QDBusMessage::createMethodCall(item.service, item.path, kItemIface, method);
    m << x << y;
    QDBusConnection::sessionBus().call(m, QDBus::NoBlock);
}

void TrayHost::scroll(const TrayItem &item, int delta, const QString &orientation) {
    QDBusMessage m = QDBusMessage::createMethodCall(item.service, item.path, kItemIface, QStringLiteral("Scroll"));
    m << delta << (orientation == QLatin1String("horizontal") ? QStringLiteral("horizontal") : QStringLiteral("vertical"));
    QDBusConnection::sessionBus().call(m, QDBus::NoBlock);
}

void TrayHost::openMenu(const TrayItem &item) {
    delete menu_;
    auto *client = new TrayMenuClient(item.service, item.menuPath, this);
    menu_ = client;
    const QString key = item.key;
    connect(client, &TrayMenuClient::layoutReady, this, [this, key](const DbusMenuLayout &root) {
        model_->setMenu(key, root);
    });
    client->aboutToShow(0);
    client->load();
}

void TrayHost::menuEvent(const TrayItem &, int id) {
    if (menu_)
        menu_->event(id, QStringLiteral("clicked"));
}

void TrayHost::menuAboutToShow(const TrayItem &, int id) {
    if (menu_)
        menu_->aboutToShow(id);
}

void TrayHost::menuClosed(const TrayItem &) {
    delete menu_; // sends "closed"
}

} // namespace island

#include "tray_host.moc"
