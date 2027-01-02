// Test double: a provider whose cards the test sets directly
#pragma once

#include "core/provider.h"

class FakeProvider : public island::Provider {
    Q_OBJECT
public:
    FakeProvider(QString id, QObject *parent = nullptr) : island::Provider(parent), m_id(std::move(id)) {}

    QString id() const override { return m_id; }
    QList<island::Card> cards() const override { return m_cards; }
    void activate(const QString &cardId, const QString &actionId) override { activated << cardId + "|" + actionId; }
    void answer(const QString &cardId, const QString &text) override { answers.append({cardId, text}); }
    void setExpanded(bool expanded) override { lastExpanded = expanded; }

    void set(QList<island::Card> cards) {
        m_cards = std::move(cards);
        emit cardsChanged();
    }
    void level(const QString &cardId, double v) {
        for (auto &c : m_cards)
            if (c.id == cardId)
                c.level = v;
        emit levelChanged(cardId, v);
    }

    QStringList activated;
    QList<QPair<QString, QString>> answers;
    bool lastExpanded = false;

private:
    QString m_id;
    QList<island::Card> m_cards;
};

inline island::Card makeCard(const QString &id, int urgency, qint64 updatedAt, const QString &title = {}) {
    island::Card c;
    c.id = id;
    c.provider = id.section('/', 0, 0);
    c.urgency = urgency;
    c.updatedAt = updatedAt;
    c.title = title.isEmpty() ? id : title;
    return c;
}
