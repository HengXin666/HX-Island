#include "ui/reminder_controller.h"

#include "ui/hub_access.h"

namespace island {

ReminderController::ReminderController(QObject *hub, QObject *parent) : QObject(parent), hub_(hub) {
    exitTimer_.setSingleShot(true);
    exitTimer_.setInterval(420); // a little longer than the QML exit (Theme.durBase + spring tail)
    connect(&exitTimer_, &QTimer::timeout, this, [this] {
        card_.clear();
        leaving_ = false;
        emit cardChanged();
        emit leavingChanged();
        emit gone();
    });
}

void ReminderController::show(const QVariantMap &card) {
    const bool wasShowing = showing() && !leaving_;
    exitTimer_.stop();
    card_ = card;
    if (leaving_) {
        leaving_ = false;
        emit leavingChanged();
    }
    emit cardChanged();
    if (!wasShowing)
        emit shown();
}

void ReminderController::act(const QString &actionId) {
    if (!showing() || leaving_)
        return;
    hub::activate(hub_, card_.value(QStringLiteral("id")).toString(), actionId);
    leaving_ = true;
    emit leavingChanged();
    exitTimer_.start();
}

void ReminderController::drop(const QString &cardId) {
    if (!showing() || leaving_ || card_.value(QStringLiteral("id")).toString() != cardId)
        return;
    leaving_ = true;
    emit leavingChanged();
    exitTimer_.start();
}

} // namespace island
