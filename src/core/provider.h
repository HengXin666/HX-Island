// Provider: one adapter that turns an app's own IPC into cards (docs/contract.md)
#pragma once

#include <QList>
#include <QObject>
#include <QProcessEnvironment>
#include <QString>
#include <QUrl>

#include "card.h"

namespace island {

class Provider : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    ~Provider() override = default;

    virtual QString id() const = 0;
    virtual QList<Card> cards() const = 0;
    virtual void activate(const QString &cardId, const QString &actionId) = 0;
    // an approval card's input field was submitted; only providers whose cards carry input implement it
    virtual void answer(const QString &cardId, const QString &text) { Q_UNUSED(cardId); Q_UNUSED(text); }
    // Default runs card.openApp as a detached command; providers with a better route (MPRIS Raise) override
    virtual void openApp(const QString &cardId);
    // Hub forwards the island's expanded state; providers that only read while expanded override this
    virtual void setExpanded(bool expanded) { Q_UNUSED(expanded); }

signals:
    void cardsChanged();
    // Voice only: a level update that must not rebuild the model
    void levelChanged(const QString &cardId, double level);
};

// Splits command like a shell (quotes honoured), expands a leading ~ and starts it detached
bool launchDetached(const QString &command);
// the same, with XDG_ACTIVATION_TOKEN set so the started (or already running) app may raise its window on Wayland
bool launchDetached(const QString &command, const QString &activationToken);

// The environment the island was started with, before main() set anything for itself (QSG_RENDER_LOOP,
// QT_QUICK_CONTROLS_STYLE, QT_QPA_PLATFORM, QT_IM_MODULE(S)). Every process the island starts gets this one, so
// apps opened from it come up with the user's own style, render loop, platform and input method (#117).
// captureLaunchEnvironment() runs first thing in main(); before it, the current environment is used.
void captureLaunchEnvironment();
void captureLaunchEnvironment(const QProcessEnvironment &env); // tests
QProcessEnvironment launchEnvironment();
// QProcess::startDetached(program, args) with launchEnvironment()
bool startDetachedClean(const QString &program, const QStringList &args, const QString &activationToken = {});

// Qt.openUrlExternally / QDesktopServices::openUrl start xdg-open with the island's own environment: route
// http(s), file and mailto through xdg-open with launchEnvironment() instead
class CleanUrlOpener : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    static void install(QObject *owner);
public slots:
    void open(const QUrl &url);
};

} // namespace island
