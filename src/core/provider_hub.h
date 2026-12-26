// ProviderHub: every provider's cards as one sorted list model, QML singleton Island.Hub (docs/contract.md)
#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QVariantMap>

#include "card.h"
#include "provider.h"

namespace island {

class ProviderHub : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QVariantMap top READ top NOTIFY topChanged)
    Q_PROPERTY(double topLevel READ topLevel NOTIFY topLevelChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool expanded READ expanded WRITE setExpanded NOTIFY expandedChanged)
public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        CardIdRole,
        ProviderRole,
        KindRole,
        TitleRole,
        SubtitleRole,
        IconRole,
        ValueRole,
        ProgressRole,
        ActiveRole,
        UrgencyRole,
        LevelRole,
        ActionsRole,
        OpenAppRole,
        UpdatedAtRole,
        PositionMsRole,
        DurationMsRole,
        RateRole,
        PositionAtRole,
    };
    Q_ENUM(Role)

    explicit ProviderHub(QObject *parent = nullptr);

    // Order breaks ties after urgency and updatedAt (lower first); the hub takes ownership when p has no parent
    void addProvider(Provider *p, int order = 0);
    QList<Provider *> providers() const;
    Provider *provider(const QString &id) const;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    const QList<Card> &rows() const { return m_rows; }
    QVariantMap top() const;
    double topLevel() const;
    int count() const { return int(m_rows.size()); }
    bool expanded() const { return m_expanded; }

    Q_INVOKABLE void activate(const QString &cardId, const QString &actionId);
    Q_INVOKABLE void openApp(const QString &cardId);
    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE void setExpanded(bool expanded);

signals:
    void topChanged();
    void topLevelChanged();
    void countChanged();
    void expandedChanged();
    void interrupt(const QVariantMap &card);

private:
    void rebuild();
    void applyRows(const QList<Card> &next);
    void updateRow(int row, const Card &next);
    void onLevel(const QString &cardId, double level);
    void emitInterrupts();
    QList<Card> collectSorted();

    struct Entry {
        QPointer<Provider> provider;
        int order = 0;
    };
    QList<Entry> m_providers;
    QList<Card> m_rows;
    QSet<QString> m_interrupted;
    QHash<QString, QPointer<Provider>> m_owner; // card id -> provider that made it
    bool m_expanded = false;
};

} // namespace island
