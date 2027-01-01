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
    // templates the collapsed pill may show, highest priority first (config `compact`, docs/providers.md)
    Q_PROPERTY(QStringList compact READ compact WRITE setCompact NOTIFY compactChanged)
    // the output (screen name) of the focused window as KWin reported it (D-Bus SetActiveOutput); empty until then
    Q_PROPERTY(QString activeOutput READ activeOutput WRITE setActiveOutput NOTIFY activeOutputChanged)
    // the outputs whose topmost window is fullscreen (D-Bus SetFullscreenOutputs): the island hides there
    Q_PROPERTY(QStringList fullscreenOutputs READ fullscreenOutputs WRITE setFullscreenOutputs NOTIFY fullscreenOutputsChanged)
    // the windows the user is looking at (D-Bus SetFrontApps): [{ pid, app, cls }], the focused one and a fullscreen
    // or maximised one on the focused screen. A card about one of these apps does not pop up (island.js inFront)
    Q_PROPERTY(QVariantList frontApps READ frontApps WRITE setFrontApps NOTIFY frontAppsChanged)
    // the expanded island's pages in flip order (config `pages`, Config::resolvePages) and whether hovering a page dot
    // switches to it
    Q_PROPERTY(QStringList pages READ pages WRITE setPages NOTIFY pagesChanged)
    Q_PROPERTY(bool pageHoverSwitch READ pageHoverSwitch WRITE setPageHoverSwitch NOTIFY pagesChanged)
    // the laptop battery's charge in percent (UPower DisplayDevice via the osd provider), -1 without one
    Q_PROPERTY(int battery READ battery WRITE setBattery NOTIFY batteryChanged)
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
        InputRole,
        AppRole,
        PidRole,
        RequesterRole,
        DetailRole,
        ItemsRole,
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
    QStringList compact() const { return m_compact; }
    void setCompact(const QStringList &kinds);
    QString activeOutput() const { return m_activeOutput; }
    void setActiveOutput(const QString &name);
    QStringList fullscreenOutputs() const { return m_fullscreenOutputs; }
    void setFullscreenOutputs(const QStringList &names);
    QVariantList frontApps() const { return m_frontApps; }
    void setFrontApps(const QVariantList &apps);
    QStringList pages() const { return m_pages; }
    void setPages(const QStringList &pages);
    bool pageHoverSwitch() const { return m_pageHoverSwitch; }
    void setPageHoverSwitch(bool on);
    int battery() const { return m_battery; }
    void setBattery(int percent);

    // a card id the hub does not hold yet goes to the provider named before its first '/' (a drop on an empty shelf)
    Q_INVOKABLE void activate(const QString &cardId, const QString &actionId);
    // the text an approval card's input field submitted (contract: input)
    Q_INVOKABLE void answer(const QString &cardId, const QString &text);
    Q_INVOKABLE void openApp(const QString &cardId);
    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE void setExpanded(bool expanded);

signals:
    void topChanged();
    void topLevelChanged();
    void countChanged();
    void expandedChanged();
    void compactChanged();
    void activeOutputChanged();
    void fullscreenOutputsChanged();
    void frontAppsChanged();
    void pagesChanged();
    void batteryChanged();
    void interrupt(const QVariantMap &card);
    // an urgency-3 card left (answered or cancelled elsewhere, or no longer urgent)
    void interruptEnded(const QString &cardId);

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
    QStringList m_compact;
    QString m_activeOutput;
    QStringList m_fullscreenOutputs;
    QVariantList m_frontApps;
    QStringList m_pages;
    bool m_pageHoverSwitch = false;
    int m_battery = -1;
};

} // namespace island
