// Provider: one adapter that turns an app's own IPC into cards (docs/contract.md)
#pragma once

#include <QList>
#include <QObject>
#include <QString>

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

} // namespace island
