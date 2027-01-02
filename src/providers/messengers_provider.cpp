// MessengersProvider (messengers_provider.h)
#include "messengers_provider.h"

#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <algorithm>

#include "../core/activation.h"
#include "../core/app_lookup.h"
#include "../core/config.h"
#include "../core/provider.h"
#include "../core/tray_dbus_types.h"
#include "../core/tray_parse.h"
#include "notify_monitor.h"
#include "notify_provider.h"

namespace island {

namespace {
const QString kWatcher = QStringLiteral("org.kde.StatusNotifierWatcher");
const QString kWatcherPath = QStringLiteral("/StatusNotifierWatcher");
const QString kItemIface = QStringLiteral("org.kde.StatusNotifierItem");
const QString kNotifications = QStringLiteral("org.freedesktop.Notifications");
const QString kNotifyPath = QStringLiteral("/org/freedesktop/Notifications");
constexpr int kBlinkWindowMs = 3000; // two New*Icon within this = the icon blinks
constexpr int kBlinkQuietMs = 4000;  // blinking stopped after this long without one
constexpr int kQuietAfterRaiseMs = 2500;
constexpr int kPollMs = 15000;       // /proc: a messenger started with no tray item yet, or one that quit
constexpr int kMaxPendingPerInstance = 100;

QString fixtureDefault() { return QStringLiteral(":/hx-island/messengers.json"); }
QString otherId(const QString &key) { return QStringLiteral("app:") + key; }
QUrl iconUrl(const QString &icon) { return QUrl(QStringLiteral("image://appicon/") + icon); }
QString plainEntry(QString e) {
    e = e.trimmed();
    if (e.endsWith(QLatin1String(".desktop")))
        e.chop(8);
    return e;
}
} // namespace

// One tray item's New* signals; icon changes are counted (blinking), the rest coalesce into one GetAll after 50 ms
class MsgItemRelay : public QObject {
    Q_OBJECT
public:
    MsgItemRelay(QObject *parent, std::function<void()> fetch, std::function<void()> icon)
        : QObject(parent), fetch_(std::move(fetch)), icon_(std::move(icon)) {
        timer_.setSingleShot(true);
        timer_.setInterval(50);
        connect(&timer_, &QTimer::timeout, this, [this] { fetch_(); });
    }
public slots:
    void onIcon() {
        icon_();
        timer_.start();
    }
    void onOther() { timer_.start(); }
    void onStatus(const QString &) { timer_.start(); }

private:
    std::function<void()> fetch_;
    std::function<void()> icon_;
    QTimer timer_;
};

MessengersProvider::MessengersProvider(QObject *parent, bool fake)
    : QObject(parent), bus_(QString()), fake_(fake), exclude_(Config::defaultMessengerExclude()) {
    clock_.start();
}

MessengersProvider::MessengersProvider(const QDBusConnection &bus, const QByteArray &busAddress, QObject *parent)
    : QObject(parent), bus_(bus), busAddress_(busAddress), exclude_(Config::defaultMessengerExclude()) {
    clock_.start();
    procSource_ = [] { return msg::readProcTable(); };
    poll_.setInterval(kPollMs);
    connect(&poll_, &QTimer::timeout, this, &MessengersProvider::rescan);
    blinkCheck_.setInterval(1000);
    connect(&blinkCheck_, &QTimer::timeout, this, &MessengersProvider::onBlinkCheck);
}

MessengersProvider::~MessengersProvider() = default;

MessengersProvider *MessengersProvider::fromFixture(const QString &file, QObject *parent) {
    auto *p = new MessengersProvider(parent, true);
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning("[messengers] fixture %s: cannot read", qPrintable(file));
        return p;
    }
    const QJsonArray list = QJsonDocument::fromJson(f.readAll()).object().value(QLatin1String("instances")).toArray();
    int n = 0;
    for (const QJsonValue &v : list) {
        const QJsonObject o = v.toObject();
        Instance in;
        in.key = o.value(QLatin1String("app")).toString();
        if (in.key.isEmpty())
            continue;
        in.app = msg::appFromKey(in.key);
        ++n;
        in.pid = o.value(QLatin1String("pid")).toInteger(1000 + n);
        in.start = quint64(o.value(QLatin1String("start")).toInteger(n * 1000));
        in.id = in.app != msg::App::None ? msg::instanceId(in.app, in.pid, in.start) : otherId(in.key);
        in.entry = in.app != msg::App::None ? QString() : in.key;
        in.icon = o.value(QLatin1String("icon")).toString(in.key);
        in.fakeUnread = o.value(QLatin1String("unread")).toBool();
        in.fakeCount = o.value(QLatin1String("count")).toInt(in.fakeUnread ? -1 : 0);
        p->instances_.insert(in.id, in);
    }
    qInfo("[messengers] fixture %s: %d instances", qPrintable(file), int(p->instances_.size()));
    p->publish();
    return p;
}

MessengersProvider *MessengersProvider::create(const QString &fixturesDir, QObject *parent) {
    if (qEnvironmentVariable("HX_ISLAND_FAKE_MESSENGERS") == QLatin1String("1") || !fixturesDir.isEmpty()) {
        QString file = qEnvironmentVariable("HX_ISLAND_FAKE_MESSENGERS_FILE");
        if (file.isEmpty() && !fixturesDir.isEmpty() && QFile::exists(QDir(fixturesDir).filePath(QStringLiteral("messengers.json"))))
            file = QDir(fixturesDir).filePath(QStringLiteral("messengers.json"));
        return fromFixture(file.isEmpty() ? fixtureDefault() : file, parent);
    }
    auto *p = new MessengersProvider(QDBusConnection::sessionBus(), qgetenv("DBUS_SESSION_BUS_ADDRESS"), parent);
    p->start();
    return p;
}

void MessengersProvider::start() {
    if (fake_ || started_)
        return;
    started_ = true;
    tray::registerDbusTypes();
    rescan();
    watchWatcher();
    if (!busAddress_.isEmpty()) {
        notifyWatcher_ = new QDBusServiceWatcher(kNotifications, bus_, QDBusServiceWatcher::WatchForOwnerChange, this);
        connect(notifyWatcher_, &QDBusServiceWatcher::serviceOwnerChanged, this,
                [this](const QString &, const QString &, const QString &owner) { startMonitor(owner); });
        askNotifyOwner();
    }
    poll_.start();
}

// ---- instances -------------------------------------------------------------------------------------------------

void MessengersProvider::rescan() {
    if (fake_ || !procSource_)
        return;
    lastRescan_ = clock_.elapsed();
    table_ = procSource_();
    QSet<QString> alive;
    for (const msg::Proc &p : msg::mains(table_)) {
        const msg::App app = msg::programOf(p);
        const QString id = msg::instanceId(app, p.pid, p.start);
        alive.insert(id);
        if (!instances_.contains(id)) {
            Instance in;
            in.id = id;
            in.app = app;
            in.key = msg::appKey(app);
            in.icon = in.key;
            in.pid = p.pid;
            in.start = p.start;
            in.exe = p.exe;
            instances_.insert(id, in);
            qInfo("[messengers] %s started (pid %lld)", qPrintable(msg::appKey(app)), p.pid);
        }
    }
    for (auto it = items_.begin(); it != items_.end(); ++it) {
        matchItem(*it);
        if (!it->instance.isEmpty())
            alive.insert(it->instance);
    }
    for (auto it = instances_.begin(); it != instances_.end();) {
        if (alive.contains(it->id) || it->app == msg::App::None) { // other apps: prune()
            ++it;
            continue;
        }
        qInfo("[messengers] %s gone (pid %lld)", qPrintable(msg::appKey(it->app)), it->pid);
        const QString gone = it->id;
        for (auto p = pendingNotes_.begin(); p != pendingNotes_.end();)
            p = p->instance == gone ? pendingNotes_.erase(p) : std::next(p);
        it = instances_.erase(it);
    }
    prune();
    publish();
}

void MessengersProvider::prune() {
    for (auto it = instances_.begin(); it != instances_.end();) {
        bool keep = it->app != msg::App::None || unread(*it);
        if (!keep && it->pid > 0 && table_.contains(it->pid))
            keep = it->start == 0 || table_.value(it->pid).start == it->start;
        for (const Item &item : std::as_const(items_))
            keep = keep || item.instance == it->id;
        if (keep) {
            ++it;
            continue;
        }
        const QString gone = it->id;
        for (auto p = pendingNotes_.begin(); p != pendingNotes_.end();)
            p = p->instance == gone ? pendingNotes_.erase(p) : std::next(p);
        it = instances_.erase(it);
    }
}

qint64 MessengersProvider::stamp() {
    // strictly increasing: two messages in one millisecond still order newest first
    lastStamp_ = std::max(lastStamp_ + 1, clock_.elapsed());
    return lastStamp_;
}

bool MessengersProvider::excluded(const QStringList &names) const {
    for (const QString &n : names)
        if (!n.isEmpty() && exclude_.contains(n, Qt::CaseInsensitive))
            return true;
    return false;
}

void MessengersProvider::setExclude(const QStringList &names) {
    QStringList clean;
    for (const QString &n : names)
        if (!n.trimmed().isEmpty())
            clean.append(n.trimmed());
    if (clean == exclude_)
        return;
    exclude_ = clean;
    emit excludeChanged();
    publish();
}

QString MessengersProvider::otherApp(const QString &entryHint, const QString &appName, qint64 pid) {
    const QString hint = plainEntry(entryHint);
    if (excluded(QStringList{hint, appName.trimmed()}))
        return {};
    DesktopEntry e;
    if (!hint.isEmpty())
        e = entryForKeys({hint});
    if (e.file.isEmpty() && !appName.trimmed().isEmpty())
        e = entryForKeys({appName.trimmed()});
    if (e.file.isEmpty() && hint.isEmpty() && pid > 0 && !fake_)
        e = entryForProcess(pid, {}); // no desktop-entry hint: the process that posted names the app
    const QString key = !e.file.isEmpty() ? e.file : !hint.isEmpty() ? hint : appName.trimmed();
    if (key.isEmpty() || excluded(QStringList{key, e.name}))
        return {};
    // which instance of the app: the poster's root process (its topmost ancestor running the same program). Two
    // roots that both run (Telegram with two -workdir, two Firefox profiles started apart) are two entries: the
    // first is app:<key>, the next app:<key>#<root pid>. An unknown root (sandboxed) is the app's first entry
    const qint64 root = appRoot(pid);
    const quint64 rootStart = root > 0 ? table_.value(root).start : 0;
    const auto running = [this](const Instance &in) {
        return in.pid > 0 && table_.contains(in.pid) && (in.start == 0 || table_.value(in.pid).start == in.start);
    };
    QString id;
    const QString first = otherId(key);
    if (root > 0) {
        for (const Instance &in : std::as_const(instances_))
            if (in.key == key && in.app == msg::App::None && in.pid == root && (in.start == 0 || in.start == rootStart))
                id = in.id;
        if (id.isEmpty()) {
            const auto f = instances_.constFind(first);
            id = f == instances_.constEnd() || !running(*f) ? first : first + QLatin1Char('#') + QString::number(root);
        }
    } else {
        id = first;
    }
    auto it = instances_.find(id);
    if (it == instances_.end()) {
        Instance in;
        in.id = id;
        in.key = key;
        in.entry = !e.file.isEmpty() ? e.file : hint;
        in.icon = !e.icon.isEmpty() ? e.icon : key;
        it = instances_.insert(id, in);
        qInfo("[messengers] %s: a message source", qPrintable(id));
    }
    if (root > 0) { // the process that posted: the entry lasts while it runs
        it->pid = root;
        it->start = rootStart;
    }
    return id;
}

qint64 MessengersProvider::appRoot(qint64 pid) const {
    if (pid <= 0 || !table_.contains(pid))
        return 0;
    const auto program = [](const msg::Proc &p) { return !p.exe.isEmpty() ? p.exe : p.comm; };
    qint64 root = pid;
    const QString mine = program(table_.value(pid));
    for (int depth = 0; depth < 32; ++depth) {
        const qint64 parent = table_.value(root).ppid;
        if (parent <= 1 || !table_.contains(parent) || program(table_.value(parent)) != mine)
            break;
        root = parent;
    }
    return root;
}

bool MessengersProvider::itemAttention(const QString &id) const {
    const auto in = instances_.constFind(id);
    const bool messenger = in != instances_.constEnd() && in->app != msg::App::None;
    for (const Item &item : items_)
        if (item.instance == id && (item.status == QLatin1String("NeedsAttention") || (messenger && item.overlay)))
            return true;
    return false;
}

int MessengersProvider::pendingFor(const QString &id) const {
    int n = 0;
    for (const PendingNote &p : pendingNotes_)
        n += p.instance == id;
    return n;
}

bool MessengersProvider::unread(const Instance &in) const {
    if (fake_)
        return in.fakeUnread;
    return (itemAttention(in.id) && !in.ackedAttention) || in.blinking || !in.notes.isEmpty() || pendingFor(in.id) > 0;
}

bool MessengersProvider::anyUnread() const {
    for (const Instance &in : instances_)
        if (unread(in) && !excluded(in))
            return true;
    return false;
}

QVariantList MessengersProvider::instances() const { return published_; }

void MessengersProvider::publish() {
    QList<const Instance *> order;
    for (const Instance &in : std::as_const(instances_))
        if (!excluded(in))
            order.append(&in);
    // WeChat first, then QQ, then the other apps; each in start order (岛仔 Target.started): the accounts' numbers
    const auto rank = [](const Instance *i) { return i->app == msg::App::WeChat ? 0 : i->app == msg::App::Qq ? 1 : 2; };
    std::sort(order.begin(), order.end(), [&rank](const Instance *a, const Instance *b) {
        if (rank(a) != rank(b))
            return rank(a) < rank(b);
        if (a->key != b->key)
            return a->key < b->key;
        return a->start != b->start ? a->start < b->start : a->pid < b->pid;
    });
    QHash<const Instance *, int> number;
    QHash<QString, int> perApp;
    for (const Instance *in : std::as_const(order))
        number.insert(in, ++perApp[in->key]);
    // the rail: newest message first; never touched ones keep the order above
    std::stable_sort(order.begin(), order.end(), [](const Instance *a, const Instance *b) { return a->lastAt > b->lastAt; });
    QVariantList list;
    for (const Instance *in : std::as_const(order)) {
        const bool u = unread(*in);
        const int notes = int(in->notes.size()) + pendingFor(in->id);
        const int count = fake_ ? (u ? in->fakeCount : 0) : !u ? 0 : notes > 0 ? notes : -1;
        list.append(QVariantMap{{QStringLiteral("id"), in->id},
                                {QStringLiteral("app"), in->key},
                                {QStringLiteral("index"), number.value(in)},
                                {QStringLiteral("unread"), u},
                                {QStringLiteral("count"), count},
                                {QStringLiteral("icon"), iconUrl(in->icon.isEmpty() ? in->key : in->icon)}});
    }
    if (list == published_)
        return;
    published_ = list;
    emit instancesChanged();
}

void MessengersProvider::track(const QString &id, const std::function<void()> &change) {
    const auto it = instances_.constFind(id);
    const bool before = it != instances_.constEnd() && unread(*it);
    change();
    const auto after = instances_.constFind(id);
    if (!before && after != instances_.constEnd() && unread(*after)) {
        instances_[id].lastAt = stamp();
        qInfo("[messengers] %s: unread", qPrintable(id));
        if (!excluded(*after))
            emit arrived(id, after->key);
    }
    publish();
}

// ---- tray items ------------------------------------------------------------------------------------------------

void MessengersProvider::watchWatcher() {
    watcher_ = new QDBusServiceWatcher(kWatcher, bus_, QDBusServiceWatcher::WatchForRegistration, this);
    connect(watcher_, &QDBusServiceWatcher::serviceRegistered, this, &MessengersProvider::onWatcherItems);
    owners_ = new QDBusServiceWatcher(QString(), bus_, QDBusServiceWatcher::WatchForUnregistration, this);
    connect(owners_, &QDBusServiceWatcher::serviceUnregistered, this, &MessengersProvider::onOwnerGone);
    bus_.connect(kWatcher, kWatcherPath, kWatcher, QStringLiteral("StatusNotifierItemRegistered"), this,
                 SLOT(onItemRegistered(QString)));
    bus_.connect(kWatcher, kWatcherPath, kWatcher, QStringLiteral("StatusNotifierItemUnregistered"), this,
                 SLOT(onItemUnregistered(QString)));
    onWatcherItems();
}

void MessengersProvider::onWatcherItems() {
    QDBusMessage m = QDBusMessage::createMethodCall(kWatcher, kWatcherPath, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("Get"));
    m << kWatcher << QStringLiteral("RegisteredStatusNotifierItems");
    auto *w = new QDBusPendingCallWatcher(bus_.asyncCall(m, 3000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusMessage r = w->reply();
        if (r.type() != QDBusMessage::ReplyMessage || r.arguments().isEmpty())
            return; // no watcher yet: serviceRegistered brings us back
        const QStringList list = r.arguments().first().value<QDBusVariant>().variant().toStringList();
        for (const QString &a : items_.keys())
            if (!list.contains(a))
                removeItem(a);
        for (const QString &a : list)
            addItem(a);
    });
}

void MessengersProvider::onItemRegistered(const QString &address) { addItem(address); }

void MessengersProvider::onItemUnregistered(const QString &address) {
    removeItem(address);
    rescan(); // the app may have quit
}

void MessengersProvider::onOwnerGone(const QString &service) {
    bool any = false;
    for (const QString &a : items_.keys())
        if (items_.value(a).service == service) {
            removeItem(a);
            any = true;
        }
    if (any)
        rescan();
}

void MessengersProvider::addItem(const QString &address) {
    if (address.isEmpty() || items_.contains(address))
        return;
    const QString service = tray::splitAddress(address).first;
    Item item;
    item.address = address;
    item.service = service;
    followItem(item);
    items_.insert(address, item);
    owners_->addWatchedService(service);
    auto *w = new QDBusPendingCallWatcher(bus_.interface()->asyncCall(QStringLiteral("GetConnectionUnixProcessID"), service), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, address](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<uint> reply = *call;
        const auto it = items_.find(address);
        if (it == items_.end())
            return;
        it->pid = reply.isValid() ? qint64(reply.value()) : 0;
        fetchItem(address);
    });
}

void MessengersProvider::followItem(Item &item) {
    if (item.relay)
        return;
    const QString address = item.address;
    const auto [service, path] = tray::splitAddress(address);
    auto *relay = new MsgItemRelay(this, [this, address] { fetchItem(address); }, [this, address] { iconChanged(address); });
    item.relay = relay;
    for (const char *sig : {"NewIcon", "NewAttentionIcon", "NewOverlayIcon"})
        bus_.connect(service, path, kItemIface, QLatin1String(sig), relay, SLOT(onIcon()));
    for (const char *sig : {"NewTitle", "NewToolTip"})
        bus_.connect(service, path, kItemIface, QLatin1String(sig), relay, SLOT(onOther()));
    bus_.connect(service, path, kItemIface, QStringLiteral("NewStatus"), relay, SLOT(onStatus(QString)));
}

void MessengersProvider::removeItem(const QString &address) {
    const auto it = items_.find(address);
    if (it == items_.end())
        return;
    delete it->relay; // its bus connections go with it
    const QString id = it->instance;
    const QString svc = it->service;
    items_.erase(it);
    bool stillWatched = false;
    for (const Item &i : std::as_const(items_))
        stillWatched = stillWatched || i.service == svc;
    if (!stillWatched)
        owners_->removeWatchedService(svc);
    if (!id.isEmpty()) {
        const auto in = instances_.find(id);
        if (in != instances_.end() && in->textOnly)
            instances_.erase(in); // known only through this item
    }
    publish();
}

void MessengersProvider::fetchItem(const QString &address) {
    if (!items_.contains(address))
        return;
    const auto [service, path] = tray::splitAddress(address);
    QDBusMessage m = QDBusMessage::createMethodCall(service, path, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("GetAll"));
    m << kItemIface;
    auto *w = new QDBusPendingCallWatcher(bus_.asyncCall(m, 3000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, address](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusMessage r = w->reply();
        if (r.type() != QDBusMessage::ReplyMessage || r.arguments().isEmpty())
            return;
        onItemProps(address, qdbus_cast<QVariantMap>(r.arguments().first()));
    });
}

void MessengersProvider::onItemProps(const QString &address, const QVariantMap &props) {
    auto it = items_.find(address);
    if (it == items_.end())
        return;
    const QString itemId = props.value(QStringLiteral("Id")).toString();
    msg::App app = msg::appFromText(itemId);
    if (app == msg::App::None)
        app = msg::appFromText(props.value(QStringLiteral("Title")).toString());
    const QString oldInstance = it->instance;
    const bool first = !it->read;
    it->read = true;
    it->textApp = app;
    // never keep or log Title / ToolTip text: a messenger may put a sender there
    const QString status = props.value(QStringLiteral("Status")).toString();
    const bool overlay = !props.value(QStringLiteral("OverlayIconName")).toString().isEmpty();
    matchItem(*it);
    if (it->instance.isEmpty() && (app != msg::App::None || !table_.contains(it->pid)) && clock_.elapsed() - lastRescan_ > 500) {
        rescan(); // a process started since the last scan
        it = items_.find(address);
        if (it == items_.end())
            return;
    }
    if (it->instance.isEmpty() && app == msg::App::None) {
        // another app's item: its entry when it asks for attention (or the app already posted a notification)
        if (it->appKey.isEmpty() && !fake_) {
            const DesktopEntry e = entryForProcess(it->pid, itemId);
            it->appKey = !e.file.isEmpty() ? e.file : itemId;
        }
        const QString other = otherId(it->appKey);
        if (!it->appKey.isEmpty() && (instances_.contains(other) || status == QLatin1String("NeedsAttention"))) {
            const QString made = otherApp(it->appKey, {}, it->pid);
            it = items_.find(address);
            if (it == items_.end())
                return;
            if (!made.isEmpty())
                it->instance = made;
        }
    }
    const QString id = it->instance;
    if (first && !id.isEmpty())
        qInfo("[messengers] tray item %s (Id %s) is %s", qPrintable(address), qPrintable(itemId), qPrintable(id));
    if (!oldInstance.isEmpty() && oldInstance != id)
        publish();
    if (id.isEmpty())
        return;
    track(id, [&] {
        auto item = items_.find(address);
        item->status = status;
        item->overlay = overlay;
        auto in = instances_.find(id);
        if (in != instances_.end() && !itemAttention(id))
            in->ackedAttention = false; // the app stopped asking: the next NeedsAttention is a new message
    });
}

void MessengersProvider::matchItem(Item &item) {
    QString id;
    if (const qint64 main = msg::mainOf(item.pid, table_)) {
        const msg::Proc &p = table_[main];
        id = msg::instanceId(msg::programOf(p), p.pid, p.start);
    } else if (item.read && item.textApp != msg::App::None && item.pid > 0) {
        // its Id says WeChat / QQ but its owner is no process we can read (another pid namespace): the item is the
        // instance
        const quint64 start = table_.contains(item.pid) ? table_.value(item.pid).start : 0;
        id = msg::instanceId(item.textApp, item.pid, start);
        if (!instances_.contains(id)) {
            Instance in;
            in.id = id;
            in.app = item.textApp;
            in.key = msg::appKey(item.textApp);
            in.icon = in.key;
            in.pid = item.pid;
            in.start = start;
            in.textOnly = true;
            instances_.insert(id, in);
        }
    }
    if (id.isEmpty() && !item.appKey.isEmpty()) {
        // another app's entry (its attention or its notifications): the one of the item's own process, else the first
        const qint64 root = appRoot(item.pid);
        for (const Instance &in : std::as_const(instances_))
            if (root > 0 && in.app == msg::App::None && in.key == item.appKey && in.pid == root)
                id = in.id;
        if (id.isEmpty() && instances_.contains(otherId(item.appKey)))
            id = otherId(item.appKey);
    }
    item.instance = instances_.contains(id) ? id : QString();
}

void MessengersProvider::iconChanged(const QString &address) {
    const QString id = items_.value(address).instance;
    if (id.isEmpty())
        return;
    const qint64 now = clock_.elapsed();
    track(id, [&] {
        auto in = instances_.find(id);
        if (in == instances_.end() || now < in->quietUntil || in->app == msg::App::None)
            return; // other apps' icons change for anything (a speed, a state): only their attention counts
        in->iconChanges.append(now);
        while (!in->iconChanges.isEmpty() && now - in->iconChanges.first() > kBlinkWindowMs)
            in->iconChanges.removeFirst();
        if (in->iconChanges.size() >= 2)
            in->blinking = true;
    });
    if (!blinkCheck_.isActive())
        for (const Instance &in : std::as_const(instances_))
            if (in.blinking)
                blinkCheck_.start();
}

void MessengersProvider::onBlinkCheck() {
    const qint64 now = clock_.elapsed();
    bool any = false;
    for (Instance &in : instances_) {
        if (in.blinking && (in.iconChanges.isEmpty() || now - in.iconChanges.last() > kBlinkQuietMs)) {
            in.blinking = false; // stopped blinking: read in the app itself
            in.iconChanges.clear();
        }
        any = any || in.blinking;
    }
    if (!any)
        blinkCheck_.stop();
    publish();
}

// ---- notifications ---------------------------------------------------------------------------------------------

bool MessengersProvider::monitoring() const { return monitor_ && monitor_->isActive(); }

void MessengersProvider::askNotifyOwner() {
    auto *ask = new QDBusPendingCallWatcher(bus_.interface()->asyncCall(QStringLiteral("GetNameOwner"), kNotifications), this);
    connect(ask, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QString> reply = *call;
        if (!monitor_)
            startMonitor(reply.isValid() ? reply.value() : QString());
    });
}

void MessengersProvider::startMonitor(const QString &owner) {
    monitor_ = std::make_unique<NotifyMonitor>(busAddress_, owner);
    connect(monitor_.get(), &NotifyMonitor::notifyCalled, this, &MessengersProvider::onNotify);
    connect(monitor_.get(), &NotifyMonitor::notifyReplied, this, &MessengersProvider::onReplied);
    connect(monitor_.get(), &NotifyMonitor::closed, this, &MessengersProvider::onClosed);
    connect(monitor_.get(), &NotifyMonitor::failed, this, [](const QString &error) {
        qWarning("[messengers] no notification monitor: %s", qPrintable(error));
    });
    connect(monitor_.get(), &NotifyMonitor::lost, this, [this, lost = monitor_.get()] {
        QTimer::singleShot(2000, this, [this, lost] {
            if (monitor_.get() != lost)
                return;
            monitor_.reset();
            askNotifyOwner();
        });
    });
}

void MessengersProvider::onNotify(const NotifyCall &call) {
    // which app: its desktop entry, else its app_name. Summary and body are never looked at, for any app
    NoteFrom from;
    from.entry = plainEntry(call.hints.value(QStringLiteral("desktop-entry")).toString());
    from.appName = call.appName.trimmed();
    from.app = msg::appFromText(from.entry);
    if (from.app == msg::App::None)
        from.app = msg::appFromText(from.appName);
    if (excluded(QStringList{from.entry, from.appName}) || (from.app != msg::App::None && excluded(QStringList{msg::appKey(from.app)})))
        return; // the system's own notifiers (messenger.exclude)
    for (int i = 0; i + 1 < call.actions.size(); i += 2)
        from.hasDefault = from.hasDefault || call.actions.at(i) == QLatin1String("default");
    const QString caller = call.sender;
    const quint32 serial = call.serial;
    const quint32 replaces = call.replacesId;
    const qint64 hintPid = call.hints.value(QStringLiteral("sender-pid")).toLongLong();
    if (hintPid > 0 || caller.isEmpty()) {
        attributeNote(caller, serial, replaces, from, hintPid);
        return;
    }
    asking_.insert(caller + QLatin1Char('#') + QString::number(serial));
    auto *w = new QDBusPendingCallWatcher(bus_.interface()->asyncCall(QStringLiteral("GetConnectionUnixProcessID"), caller), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, caller, serial, replaces, from](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<uint> reply = *call;
        attributeNote(caller, serial, replaces, from, reply.isValid() ? qint64(reply.value()) : 0);
    });
}

void MessengersProvider::attributeNote(const QString &caller, quint32 serial, quint32 replaces, const NoteFrom &from, qint64 pid) {
    const msg::App app = from.app;
    const QString key = caller + QLatin1Char('#') + QString::number(serial);
    asking_.remove(key);
    const bool answered = earlyReplies_.contains(key);
    const quint32 early = earlyReplies_.take(key);
    qint64 main = msg::mainOf(pid, table_);
    if ((main == 0 || app == msg::App::None) && pid > 0 && !table_.contains(pid))
        rescan();
    if (main == 0 && pid > 0)
        main = msg::mainOf(pid, table_);
    QString id;
    if (app == msg::App::None) {
        // another app: one entry per app (browsers' web notifications under the browser)
        id = otherApp(from.entry, from.appName, pid);
        if (id.isEmpty())
            return;
    } else if (main && msg::programOf(table_.value(main)) == app) {
        const msg::Proc &p = table_[main];
        id = msg::instanceId(app, p.pid, p.start);
    } else {
        // the sender is no process of ours to read: only an app with exactly one instance can own it
        QStringList of;
        for (const Instance &in : std::as_const(instances_))
            if (in.app == app)
                of.append(in.id);
        if (of.size() == 1)
            id = of.first();
    }
    if (id.isEmpty() || !instances_.contains(id)) {
        qInfo("[messengers] a %s notification from pid %lld: no single instance owns it", qPrintable(msg::appKey(app)), pid);
        return;
    }
    if (pendingFor(id) >= kMaxPendingPerInstance)
        return;
    for (Instance &in : instances_)
        in.notes.remove(replaces); // a replaced notification is this one now
    Instance &in = instances_[id];
    in.lastAt = stamp();
    if (answered) {
        in.notes.insert(early);
        if (from.hasDefault)
            in.defaultNote = early;
    } else {
        pendingNotes_.insert(key, PendingNote{id, clock_.elapsed(), from.hasDefault});
    }
    publish();
    // every new message is an arrival, also when the instance was unread already
    qInfo("[messengers] %s: notification", qPrintable(id));
    emit arrived(id, in.key);
}

void MessengersProvider::onReplied(const QString &caller, quint32 serial, quint32 id) {
    const QString key = caller + QLatin1Char('#') + QString::number(serial);
    const auto it = pendingNotes_.find(key);
    if (it == pendingNotes_.end()) {
        if (asking_.contains(key))
            earlyReplies_.insert(key, id); // the pid lookup is still on its way
        return;
    }
    const QString instance = it->instance;
    const bool hasDefault = it->hasDefault;
    pendingNotes_.erase(it);
    const auto in = instances_.find(instance);
    if (in != instances_.end()) {
        in->notes.insert(id);
        if (hasDefault)
            in->defaultNote = id;
    }
    publish();
}

void MessengersProvider::onClosed(quint32 id, quint32 reason) {
    // 2 dismissed by the user, 3 closed by the app (read there); 1 expired stays unread
    if (reason != 2 && reason != 3)
        return;
    for (Instance &in : instances_) {
        in.notes.remove(id);
        if (in.defaultNote == id)
            in.defaultNote = 0;
    }
    publish();
}

// ---- activate --------------------------------------------------------------------------------------------------

void MessengersProvider::clearUnread(Instance &in) {
    in.notes.clear();
    in.defaultNote = 0;
    for (auto p = pendingNotes_.begin(); p != pendingNotes_.end();)
        p = p->instance == in.id ? pendingNotes_.erase(p) : std::next(p);
    in.blinking = false;
    in.iconChanges.clear();
    in.ackedAttention = itemAttention(in.id);
    in.quietUntil = clock_.elapsed() + kQuietAfterRaiseMs;
    in.fakeUnread = false;
    in.fakeCount = 0;
}

void MessengersProvider::activate(const QString &id) {
    const auto it = instances_.find(id);
    if (it == instances_.end()) {
        // gone (quit, or its pid now runs something else): never raise another instance in its place
        qInfo("[messengers] activate %s: no such instance", qPrintable(id));
        emit activated(id, QStringLiteral("gone"));
        return;
    }
    const quint32 note = it->defaultNote && it->notes.contains(it->defaultNote) ? it->defaultNote : 0;
    clearUnread(*it);
    publish();
    if (fake_) {
        emit activated(id, QStringLiteral("fake"));
        return;
    }
    QString address;
    for (const Item &item : std::as_const(items_))
        if (item.instance == id)
            address = item.address;
    if (address.isEmpty()) {
        invokeDefault(id, note);
        return;
    }
    raise(id, address, note);
}

void MessengersProvider::raise(const QString &id, const QString &address, quint32 note) {
    requestActivationToken(this, [this, id, address, note](const QString &token) {
        const auto [service, path] = tray::splitAddress(address);
        if (!token.isEmpty()) {
            // KDE's SNI extension: the token the item raises its window with (no reply awaited)
            QDBusMessage t = QDBusMessage::createMethodCall(service, path, kItemIface, QStringLiteral("ProvideXdgActivationToken"));
            t << token;
            t.setAutoStartService(false);
            bus_.asyncCall(t, 3000);
        }
        QDBusMessage m = QDBusMessage::createMethodCall(service, path, kItemIface, QStringLiteral("Activate"));
        m << 0 << 0;
        auto *w = new QDBusPendingCallWatcher(bus_.asyncCall(m, 3000), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, id, note](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            if (w->isError()) {
                qInfo("[messengers] activate %s: tray item said %s", qPrintable(id), qPrintable(w->error().name()));
                invokeDefault(id, note);
                return;
            }
            qInfo("[messengers] activate %s: tray item", qPrintable(id));
            emit activated(id, QStringLiteral("sni"));
        });
    });
}

void MessengersProvider::invokeDefault(const QString &id, quint32 note) {
    if (!note) {
        launchFallback(id);
        return;
    }
    // the notification's default action through the server (Plasma's org.kde.NotificationManager), which tells the
    // app (ActivationToken + ActionInvoked): the app opens exactly that chat / window
    QDBusMessage m = QDBusMessage::createMethodCall(kNotifications, kNotifyPath, QStringLiteral("org.kde.NotificationManager"),
                                                    QStringLiteral("InvokeAction"));
    m << note << QStringLiteral("default");
    m.setAutoStartService(false);
    auto *w = new QDBusPendingCallWatcher(bus_.asyncCall(m, 3000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, id](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        if (w->isError()) {
            qInfo("[messengers] activate %s: the server said %s", qPrintable(id), qPrintable(w->error().name()));
            launchFallback(id);
            return;
        }
        qInfo("[messengers] activate %s: notification default action", qPrintable(id));
        emit activated(id, QStringLiteral("action"));
    });
}

void MessengersProvider::launchFallback(const QString &id) {
    const auto it = instances_.constFind(id);
    if (it == instances_.constEnd()) {
        emit activated(id, QStringLiteral("gone"));
        return;
    }
    if (it->app == msg::App::None) {
        // another app: its desktop entry, started with a token (a running single-instance app raises its window)
        const QString command = desktopLaunchCommand(it->entry);
        if (command.isEmpty()) {
            qInfo("[messengers] activate %s: no desktop entry", qPrintable(id));
            emit activated(id, QStringLiteral("refused"));
            return;
        }
        requestActivationToken(this, [this, id, command](const QString &token) {
            const bool ok = launchDetached(command, token);
            qInfo("[messengers] activate %s: desktop entry (%s)", qPrintable(id), ok ? "ok" : "failed");
            emit activated(id, ok ? QStringLiteral("launch") : QStringLiteral("refused"));
        });
        return;
    }
    int same = 0;
    for (const Instance &in : std::as_const(instances_))
        same += in.app == it->app;
    // starting the program again raises the running one only when it is the only one; with two or more it could
    // raise (or start) another account
    if (same != 1 || it->exe.isEmpty()) {
        qInfo("[messengers] activate %s: no tray item and %d instances, not guessing", qPrintable(id), same);
        emit activated(id, QStringLiteral("refused"));
        return;
    }
    const QString exe = it->exe;
    requestActivationToken(this, [this, id, exe](const QString &token) {
        const bool ok = startDetachedClean(exe, {}, token);
        qInfo("[messengers] activate %s: started %s again (%s)", qPrintable(id), qPrintable(exe), ok ? "ok" : "failed");
        emit activated(id, ok ? QStringLiteral("launch") : QStringLiteral("refused"));
    });
}

void MessengersProvider::simulateArrival(const QString &id) {
    if (!fake_)
        return;
    const auto it = instances_.find(id);
    if (it == instances_.end())
        return;
    it->fakeUnread = true;
    it->fakeCount = it->fakeCount > 0 ? it->fakeCount + 1 : 1;
    it->lastAt = stamp();
    publish();
    emit arrived(id, it->key);
}

} // namespace island

#include "messengers_provider.moc"
