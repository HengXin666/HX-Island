// ReminderController: the one urgency-3 card on screen. Every screen's ReminderSurface binds to it, so acting on one
// screen starts the exit on all of them; after the exit the screen manager unmaps every reminder surface
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantMap>

namespace island {

class ReminderController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap card READ card NOTIFY cardChanged)
    Q_PROPERTY(bool leaving READ leaving NOTIFY leavingChanged)
public:
    explicit ReminderController(QObject *hub, QObject *parent = nullptr);
    QVariantMap card() const { return card_; }
    bool leaving() const { return leaving_; }
    bool showing() const { return !card_.isEmpty(); }

    void show(const QVariantMap &card);
    Q_INVOKABLE void act(const QString &actionId);
    // the card left the hub (answered or cancelled elsewhere): play the exit, or a stale card would hold the island
    void drop(const QString &cardId);
    void setExitMs(int ms) { exitTimer_.setInterval(ms); }

signals:
    void cardChanged();
    void leavingChanged();
    void shown();
    void gone();

private:
    QObject *hub_;
    QVariantMap card_;
    bool leaving_ = false;
    QTimer exitTimer_;
};

} // namespace island
