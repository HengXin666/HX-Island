// NotifyMonitor: private libdbus connection, BecomeMonitor, and decoding of the few messages it asks for
#include "notify_monitor.h"

#include <QMutex>
#include <thread>
#include <utility>

#include <dbus/dbus.h>

namespace island {

namespace {

constexpr const char *kIface = "org.freedesktop.Notifications";

QString str(DBusMessageIter *it) {
    const char *s = nullptr;
    dbus_message_iter_get_basic(it, &s);
    return QString::fromUtf8(s ? s : "");
}

quint32 u32(DBusMessageIter *it) {
    dbus_uint32_t v = 0;
    dbus_message_iter_get_basic(it, &v);
    return v;
}

// a hint's value when it is a plain one; image-data and other containers give an invalid QVariant
QVariant basic(DBusMessageIter *it) {
    switch (dbus_message_iter_get_arg_type(it)) {
    case DBUS_TYPE_STRING:
    case DBUS_TYPE_OBJECT_PATH:
        return str(it);
    case DBUS_TYPE_BOOLEAN: {
        dbus_bool_t b = false;
        dbus_message_iter_get_basic(it, &b);
        return bool(b);
    }
    case DBUS_TYPE_BYTE: {
        unsigned char v = 0;
        dbus_message_iter_get_basic(it, &v);
        return int(v);
    }
    case DBUS_TYPE_INT32: {
        dbus_int32_t v = 0;
        dbus_message_iter_get_basic(it, &v);
        return qlonglong(v);
    }
    case DBUS_TYPE_UINT32:
        return qlonglong(u32(it));
    case DBUS_TYPE_INT64: {
        dbus_int64_t v = 0;
        dbus_message_iter_get_basic(it, &v);
        return qlonglong(v);
    }
    case DBUS_TYPE_UINT64: {
        dbus_uint64_t v = 0;
        dbus_message_iter_get_basic(it, &v);
        return qlonglong(v);
    }
    default:
        return {};
    }
}

// image-data (iiibiiay): the raw pixels as a map, or invalid when malformed or too large
QVariant imageData(DBusMessageIter *it) {
    if (dbus_message_iter_get_arg_type(it) != DBUS_TYPE_STRUCT)
        return {};
    DBusMessageIter s;
    dbus_message_iter_recurse(it, &s);
    dbus_int32_t v[6] = {};
    const int types[6] = {DBUS_TYPE_INT32, DBUS_TYPE_INT32, DBUS_TYPE_INT32, DBUS_TYPE_BOOLEAN, DBUS_TYPE_INT32, DBUS_TYPE_INT32};
    for (int i = 0; i < 6; ++i) {
        if (dbus_message_iter_get_arg_type(&s) != types[i])
            return {};
        if (types[i] == DBUS_TYPE_BOOLEAN) {
            dbus_bool_t b = false;
            dbus_message_iter_get_basic(&s, &b);
            v[i] = b;
        } else {
            dbus_message_iter_get_basic(&s, &v[i]);
        }
        dbus_message_iter_next(&s);
    }
    if (dbus_message_iter_get_arg_type(&s) != DBUS_TYPE_ARRAY || dbus_message_iter_get_element_type(&s) != DBUS_TYPE_BYTE)
        return {};
    DBusMessageIter bytes;
    dbus_message_iter_recurse(&s, &bytes);
    const unsigned char *data = nullptr;
    int n = 0;
    dbus_message_iter_get_fixed_array(&bytes, &data, &n);
    if (n <= 0 || n > 8 * 1024 * 1024)
        return {};
    return QVariantMap{{QStringLiteral("width"), v[0]},     {QStringLiteral("height"), v[1]},
                       {QStringLiteral("rowstride"), v[2]}, {QStringLiteral("alpha"), bool(v[3])},
                       {QStringLiteral("bits"), v[4]},      {QStringLiteral("channels"), v[5]},
                       {QStringLiteral("data"), QByteArray(reinterpret_cast<const char *>(data), n)}};
}

// Notify(susssasa{sv}i)
bool decodeNotify(DBusMessage *msg, NotifyCall &call) {
    if (qstrcmp(dbus_message_get_signature(msg), "susssasa{sv}i") != 0)
        return false;
    DBusMessageIter it;
    dbus_message_iter_init(msg, &it);
    call.appName = str(&it);
    dbus_message_iter_next(&it);
    call.replacesId = u32(&it);
    dbus_message_iter_next(&it);
    call.appIcon = str(&it);
    dbus_message_iter_next(&it);
    call.summary = str(&it);
    dbus_message_iter_next(&it);
    call.body = str(&it);
    dbus_message_iter_next(&it);
    DBusMessageIter arr;
    dbus_message_iter_recurse(&it, &arr);
    while (dbus_message_iter_get_arg_type(&arr) == DBUS_TYPE_STRING) {
        call.actions.append(str(&arr));
        dbus_message_iter_next(&arr);
    }
    dbus_message_iter_next(&it);
    DBusMessageIter dict;
    dbus_message_iter_recurse(&it, &dict);
    while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY) {
        DBusMessageIter entry, value;
        dbus_message_iter_recurse(&dict, &entry);
        const QString key = str(&entry);
        dbus_message_iter_next(&entry);
        dbus_message_iter_recurse(&entry, &value);
        const bool image = key == QLatin1String("image-data") || key == QLatin1String("image_data") || key == QLatin1String("icon_data");
        const QVariant v = image ? imageData(&value) : basic(&value);
        if (v.isValid())
            call.hints.insert(image ? QStringLiteral("image-data") : key, v);
        dbus_message_iter_next(&dict);
    }
    dbus_message_iter_next(&it);
    dbus_int32_t timeout = -1;
    dbus_message_iter_get_basic(&it, &timeout);
    call.timeout = timeout;
    call.sender = QString::fromUtf8(dbus_message_get_sender(msg) ? dbus_message_get_sender(msg) : "");
    call.serial = dbus_message_get_serial(msg);
    return true;
}

} // namespace

// what the connecting thread leaves for the monitor; whichever side comes last closes a connection nobody took
struct NotifyMonitor::Handoff {
    QMutex mutex;
    DBusConnection *conn = nullptr;
    QString error;
    bool done = false;
    bool abandoned = false; // the monitor was destroyed first
};

namespace {

void dropConnection(DBusConnection *conn) {
    if (!conn)
        return;
    dbus_connection_close(conn);
    dbus_connection_unref(conn);
}

// blocking: open a private connection, Hello, BecomeMonitor(rules); runs off the GUI thread
DBusConnection *connectMonitor(const QByteArray &address, const QString &server, QString &error) {
    DBusError err;
    dbus_error_init(&err);
    DBusConnection *conn = address.isEmpty() ? nullptr : dbus_connection_open_private(address.constData(), &err);
    if (conn && !dbus_bus_register(conn, &err)) {
        dropConnection(conn);
        conn = nullptr;
    }
    if (!conn) {
        error = address.isEmpty() ? QStringLiteral("no session bus") : QString::fromUtf8(err.message);
        dbus_error_free(&err);
        return nullptr;
    }
    dbus_connection_set_exit_on_disconnect(conn, false);

    QList<QByteArray> rules{QByteArrayLiteral("type='method_call',interface='org.freedesktop.Notifications',member='Notify'")};
    if (!server.isEmpty()) {
        const QByteArray s = server.toUtf8();
        rules << "type='method_return',sender='" + s + "'"
              << "type='signal',sender='" + s + "',interface='org.freedesktop.Notifications',member='NotificationClosed'"
              << "type='signal',sender='" + s + "',interface='org.freedesktop.Notifications',member='ActionInvoked'";
    }
    DBusMessage *call = dbus_message_new_method_call("org.freedesktop.DBus", "/org/freedesktop/DBus",
                                                     "org.freedesktop.DBus.Monitoring", "BecomeMonitor");
    DBusMessageIter it, arr;
    dbus_message_iter_init_append(call, &it);
    dbus_message_iter_open_container(&it, DBUS_TYPE_ARRAY, "s", &arr);
    for (const QByteArray &r : std::as_const(rules)) {
        const char *p = r.constData();
        dbus_message_iter_append_basic(&arr, DBUS_TYPE_STRING, &p);
    }
    dbus_message_iter_close_container(&it, &arr);
    const dbus_uint32_t flags = 0;
    dbus_message_iter_append_basic(&it, DBUS_TYPE_UINT32, &flags);
    DBusMessage *reply = dbus_connection_send_with_reply_and_block(conn, call, 2000, &err);
    dbus_message_unref(call);
    if (!reply) {
        error = QString::fromUtf8(err.message);
        dbus_error_free(&err);
        dropConnection(conn);
        return nullptr;
    }
    dbus_message_unref(reply);
    int fd = -1;
    if (!dbus_connection_get_unix_fd(conn, &fd) || fd < 0) {
        error = QStringLiteral("no fd for the monitor connection");
        dropConnection(conn);
        return nullptr;
    }
    return conn;
}

} // namespace

NotifyMonitor::NotifyMonitor(const QByteArray &address, const QString &server, QObject *parent)
    : QObject(parent), m_handoff(std::make_shared<Handoff>()), m_server(server) {
    if (address.isEmpty()) {
        m_error = QStringLiteral("no session bus");
        QMetaObject::invokeMethod(this, [this] { emit failed(m_error); }, Qt::QueuedConnection);
        return;
    }
    dbus_threads_init_default(); // the connection is made on one thread and read on another
    m_connecting = true;
    std::thread([handoff = m_handoff, address, server, self = this] {
        QString error;
        DBusConnection *conn = connectMonitor(address, server, error);
        QMutexLocker lock(&handoff->mutex);
        handoff->done = true;
        if (handoff->abandoned) {
            dropConnection(conn);
            return;
        }
        handoff->conn = conn;
        handoff->error = error;
        // not abandoned: the destructor waits on this mutex, so self is alive here. A queued call to an object
        // destroyed before it runs is dropped; the destructor then closes what is left in the handoff
        QMetaObject::invokeMethod(self, &NotifyMonitor::adopt, Qt::QueuedConnection);
    }).detach();
}

void NotifyMonitor::adopt() {
    DBusConnection *conn = nullptr;
    {
        QMutexLocker lock(&m_handoff->mutex);
        conn = std::exchange(m_handoff->conn, nullptr);
        m_error = m_handoff->error;
    }
    m_connecting = false;
    int fd = -1;
    if (!conn || !dbus_connection_get_unix_fd(conn, &fd) || fd < 0) {
        dropConnection(conn);
        if (m_error.isEmpty())
            m_error = QStringLiteral("no monitor connection");
        emit failed(m_error);
        return;
    }
    m_conn = conn;
    m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &NotifyMonitor::onReadable);
    emit ready();
    onReadable(); // what arrived together with the BecomeMonitor reply
}

NotifyMonitor::~NotifyMonitor() {
    {
        QMutexLocker lock(&m_handoff->mutex);
        m_handoff->abandoned = true;
        dropConnection(std::exchange(m_handoff->conn, nullptr)); // finished but never adopted
    }
    close();
}

void NotifyMonitor::close() {
    if (!m_conn)
        return;
    delete m_notifier;
    m_notifier = nullptr;
    dbus_connection_close(m_conn);
    dbus_connection_unref(m_conn);
    m_conn = nullptr;
}

void NotifyMonitor::onReadable() {
    if (!m_conn)
        return;
    // reads what the socket has without blocking; popping (not dispatching) never makes libdbus answer anything
    dbus_connection_read_write(m_conn, 0);
    while (DBusMessage *msg = dbus_connection_pop_message(m_conn)) {
        handle(msg);
        dbus_message_unref(msg);
        if (!m_conn)
            return;
    }
    if (!dbus_connection_get_is_connected(m_conn)) {
        close();
        emit lost();
    }
}

void NotifyMonitor::handle(DBusMessage *msg) {
    switch (dbus_message_get_type(msg)) {
    case DBUS_MESSAGE_TYPE_METHOD_CALL: {
        NotifyCall call;
        if (dbus_message_is_method_call(msg, kIface, "Notify") && decodeNotify(msg, call))
            emit notifyCalled(call);
        return;
    }
    case DBUS_MESSAGE_TYPE_METHOD_RETURN: {
        if (qstrcmp(dbus_message_get_signature(msg), "u") != 0 || !dbus_message_get_destination(msg))
            return;
        DBusMessageIter it;
        dbus_message_iter_init(msg, &it);
        emit notifyReplied(QString::fromUtf8(dbus_message_get_destination(msg)), dbus_message_get_reply_serial(msg), u32(&it));
        return;
    }
    case DBUS_MESSAGE_TYPE_SIGNAL: {
        DBusMessageIter it;
        if (dbus_message_is_signal(msg, kIface, "NotificationClosed") &&
            qstrcmp(dbus_message_get_signature(msg), "uu") == 0) {
            dbus_message_iter_init(msg, &it);
            const quint32 id = u32(&it);
            dbus_message_iter_next(&it);
            emit closed(id, u32(&it));
        } else if (dbus_message_is_signal(msg, kIface, "ActionInvoked") &&
                   qstrcmp(dbus_message_get_signature(msg), "us") == 0) {
            dbus_message_iter_init(msg, &it);
            const quint32 id = u32(&it);
            dbus_message_iter_next(&it);
            emit invoked(id, str(&it));
        }
        return;
    }
    default:
        return;
    }
}

} // namespace island
