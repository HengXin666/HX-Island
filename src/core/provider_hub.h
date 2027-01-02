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
    // config.json general.hover_switch: hovering a page glyph in the expanded header switches to that page
    Q_PROPERTY(bool hoverSwitch READ hoverSwitch WRITE setHoverSwitch NOTIFY hoverSwitchChanged)
    // config.json pages.enabled ({page key: bool}, settings 页面管理): a page set false leaves the island's ring
    Q_PROPERTY(QVariantMap pagesEnabled READ pagesEnabled WRITE setPagesEnabled NOTIFY pagesEnabledChanged)
    // config.json pages.order (page keys, settings 页面管理 drag order): the island's page order; pages it leaves out
    // follow in 岛仔's default order (island.js pagePos)
    Q_PROPERTY(QStringList pagesOrder READ pagesOrder WRITE setPagesOrder NOTIFY pagesOrderChanged)
    // config.json appearance.shape (settings 外观 形状): "notch" (刘海, 岛仔's default) or "capsule" (胶囊)
    Q_PROPERTY(QString islandShape READ islandShape WRITE setIslandShape NOTIFY islandShapeChanged)
    // config.json general (settings 通用 / 页面管理): the resident bar reads resident_order, show_clock, show_battery,
    // show_weather, show_quota, show_performance, show_wireless, pet
    Q_PROPERTY(QVariantMap general READ general WRITE setGeneral NOTIFY generalChanged)
    // config.json position (settings 位置): display "" = the focused window's screen (default) | "primary"
    Q_PROPERTY(QVariantMap position READ position WRITE setPosition NOTIFY positionChanged)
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
    // deletes it now (its cards leave with the next rebuild); config reload turns a provider off or rebuilds it
    void removeProvider(Provider *p);
    void setProviderOrder(Provider *p, int order);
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
    bool hoverSwitch() const { return m_hoverSwitch; }
    void setHoverSwitch(bool on);
    QVariantMap pagesEnabled() const { return m_pagesEnabled; }
    void setPagesEnabled(const QVariantMap &enabled);
    QStringList pagesOrder() const { return m_pagesOrder; }
    void setPagesOrder(const QStringList &order);
    QString islandShape() const { return m_islandShape; }
    void setIslandShape(const QString &shape);
    QVariantMap general() const { return m_general; }
    void setGeneral(const QVariantMap &general);
    QVariantMap position() const { return m_position; }
    void setPosition(const QVariantMap &position);

    // a card id the hub does not hold yet goes to the provider named before its first '/' (a drop on an empty shelf).
    // An action "settings:<section>" goes to no provider: the hub emits settingsRequested(section)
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
    void hoverSwitchChanged();
    void pagesEnabledChanged();
    void pagesOrderChanged();
    void islandShapeChanged();
    void generalChanged();
    void positionChanged();
    void interrupt(const QVariantMap &card);
    // a card's action asked for the settings window at that section (the weather card's 去设置: "weather")
    void settingsRequested(const QString &section);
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
    bool m_hoverSwitch = false;
    QVariantMap m_pagesEnabled;
    QStringList m_pagesOrder;
    QString m_islandShape = QStringLiteral("notch");
    QVariantMap m_general;
    QVariantMap m_position;
};

} // namespace island
