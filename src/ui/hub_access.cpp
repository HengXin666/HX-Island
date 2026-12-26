#include "ui/hub_access.h"

#include <QJsonObject>
#include <QMetaMethod>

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

} // namespace island::hub

#include "hub_access.moc"
