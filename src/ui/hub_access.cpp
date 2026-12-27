#include "ui/hub_access.h"

#include <QJsonObject>
#include <QMetaMethod>
#include <QMetaProperty>

namespace island::hub {

namespace {

// Receives interrupt(...) with any of the parameter types the hub may declare
class InterruptRelay : public QObject {
    Q_OBJECT
public:
    InterruptRelay(QObject *parent, std::function<void(const QVariantMap &)> fn) : QObject(parent), fn_(std::move(fn)) {}
public slots:
    void onMap(const QVariantMap &card) { fn_(card); }
    void onVariant(const QVariant &card) { fn_(card.toMap()); }
    void onJson(const QJsonObject &card) { fn_(card.toVariantMap()); }

private:
    std::function<void(const QVariantMap &)> fn_;
};

class IdRelay : public QObject {
    Q_OBJECT
public:
    IdRelay(QObject *parent, std::function<void(const QString &)> fn) : QObject(parent), fn_(std::move(fn)) {}
public slots:
    void onId(const QString &id) { fn_(id); }

private:
    std::function<void(const QString &)> fn_;
};

class PropertyRelay : public QObject {
    Q_OBJECT
public:
    PropertyRelay(QObject *parent, std::function<void()> fn) : QObject(parent), fn_(std::move(fn)) {}
public slots:
    void changed() { fn_(); }

private:
    std::function<void()> fn_;
};

} // namespace

void setExpanded(QObject *hub, bool expanded) {
    if (!hub)
        return;
    if (!QMetaObject::invokeMethod(hub, "setExpanded", Q_ARG(bool, expanded)))
        hub->setProperty("expanded", expanded);
}

void activate(QObject *hub, const QString &cardId, const QString &actionId) {
    if (hub)
        QMetaObject::invokeMethod(hub, "activate", Q_ARG(QString, cardId), Q_ARG(QString, actionId));
}

bool onInterrupt(QObject *hub, QObject *context, std::function<void(const QVariantMap &)> fn) {
    if (!hub)
        return false;
    const QMetaObject *mo = hub->metaObject();
    for (int i = mo->methodOffset(); i < mo->methodCount(); ++i) {
        const QMetaMethod m = mo->method(i);
        if (m.methodType() != QMetaMethod::Signal || m.name() != "interrupt" || m.parameterCount() != 1)
            continue;
        auto *relay = new InterruptRelay(context, std::move(fn));
        const QByteArray type = m.parameterTypeName(0);
        const char *slot = type == "QVariantMap" ? "onMap(QVariantMap)"
                           : type == "QJsonObject" ? "onJson(QJsonObject)"
                                                   : "onVariant(QVariant)";
        const QMetaObject *rmo = relay->metaObject();
        return QObject::connect(hub, m, relay, rmo->method(rmo->indexOfSlot(slot)));
    }
    qWarning("[hub] no interrupt(card) signal: reminders will not drop");
    return false;
}

void onInterruptEnded(QObject *hub, QObject *context, std::function<void(const QString &)> fn) {
    if (!hub)
        return;
    const QMetaObject *mo = hub->metaObject();
    const int i = mo->indexOfSignal("interruptEnded(QString)");
    if (i < 0)
        return;
    auto *relay = new IdRelay(context, std::move(fn));
    const QMetaObject *rmo = relay->metaObject();
    QObject::connect(hub, mo->method(i), relay, rmo->method(rmo->indexOfSlot("onId(QString)")));
}

void onActiveOutput(QObject *hub, QObject *context, std::function<void(const QString &)> fn) {
    if (!hub)
        return;
    const QMetaObject *mo = hub->metaObject();
    const int i = mo->indexOfProperty("activeOutput");
    if (i < 0)
        return;
    const QMetaProperty prop = mo->property(i);
    auto read = [hub, prop, fn] { fn(prop.read(hub).toString()); };
    if (prop.hasNotifySignal()) {
        auto *relay = new PropertyRelay(context, read);
        const QMetaObject *rmo = relay->metaObject();
        QObject::connect(hub, prop.notifySignal(), relay, rmo->method(rmo->indexOfSlot("changed()")));
    }
    read();
}

} // namespace island::hub

#include "hub_access.moc"
