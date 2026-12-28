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
        for (const QString &a : items)
            addItem(a);
    });
}

void TrayHost::onWatcherDown() {
    qInfo("[tray] watcher gone");
    qDeleteAll(watches_);
    watches_.clear();
    keys_.clear();
    model_->clear();
    model_->setHosting(false);
}

void TrayHost::onItemRegistered(const QString &address) {
    addItem(address);
}

void TrayHost::onItemUnregistered(const QString &address) {
    removeItem(address);
}

void TrayHost::addItem(const QString &address) {
    if (address.isEmpty() || keys_.contains(address))
        return;
    const auto [service, path] = tray::splitAddress(address);
    keys_.insert(address, QStringLiteral("t%1").arg(nextKey_++));
    watches_.insert(address, new TrayItemWatch(this, address, service, path));
    fetch(address);
}

void TrayHost::removeItem(const QString &address) {
    const QString key = keys_.take(address);
    delete watches_.take(address);
    apps_.remove(address);
    if (!key.isEmpty())
        model_->remove(key);
}

void TrayHost::fetch(const QString &address) {
    const QString key = keys_.value(address);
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
        if (r.type() != QDBusMessage::ReplyMessage || r.arguments().isEmpty() || keys_.value(address) != key)
            return;
        QVariantMap raw;
        r.arguments().first().value<QDBusArgument>() >> raw;
        TrayItem item = model_->find(key) ? *model_->find(key) : TrayItem{};
        item.key = key;
        item.address = address;
        item.service = service;
        item.path = path;
        tray::applyProperties(item, tray::normalizeItemProps(raw));
        if (const auto app = apps_.constFind(address); app != apps_.constEnd()) {
            item.appName = app->name;
            item.appIcon = app->icon;
            item.program = app->program;
        } else {
            lookUpApp(address, service, item.id);
        }
        model_->upsert(std::move(item));
    });
}

// the item's owner process -> its desktop entry (name, icon), so an item without a title or a drawable icon still
// says what it is
void TrayHost::lookUpApp(const QString &address, const QString &service, const QString &itemId) {
    apps_.insert(address, {}); // once per item, even when the bus does not answer
    QDBusConnection bus = QDBusConnection::sessionBus();
    auto *w = new QDBusPendingCallWatcher(bus.interface()->asyncCall(QStringLiteral("GetConnectionUnixProcessID"), service), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, address, itemId](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<uint> reply = *call;
        if (reply.isError() || !apps_.contains(address))
            return;
        const AppInfo app = appForProcess(reply.value(), itemId);
        apps_.insert(address, app);
        const TrayItem *found = model_->find(keys_.value(address));
        if (!found)
            return;
        TrayItem item = *found;
        item.appName = app.name;
        item.appIcon = app.icon;
        item.program = app.program;
        model_->upsert(std::move(item));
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
