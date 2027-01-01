// FixtureHub: stand-in for islandcore's ProviderHub (docs/contract.md) fed from DIR/cards.json, for dev runs,
// screenshots and builds without islandcore. Same roles, `top`, `count`, activate, openApp, setExpanded and
// interrupt; plus setScene() so the shooter can switch between the fixture's scenes.
#pragma once

#include <QAbstractListModel>
#include <QJsonObject>
#include <QList>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

namespace island {

class FixtureHub : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QVariantMap top READ top NOTIFY topChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(double topLevel READ topLevel NOTIFY topLevelChanged)
    Q_PROPERTY(QString scene READ scene NOTIFY sceneChanged)
    Q_PROPERTY(QStringList scenes READ scenes CONSTANT)
    // as ProviderHub::compact: templates the collapsed pill may show, highest priority first (cards.json "compact")
    Q_PROPERTY(QStringList compact READ compact NOTIFY compactChanged)
    // as ProviderHub: the expanded island's pages (cards.json "pages": [keys]) and the battery ring (cards.json
    // "battery", -1 for none); a shot may change both (setPages, setBattery)
    Q_PROPERTY(QStringList pages READ pages WRITE setPages NOTIFY pagesChanged)
    Q_PROPERTY(bool pageHoverSwitch READ pageHoverSwitch CONSTANT)
    Q_PROPERTY(int battery READ battery WRITE setBattery NOTIFY batteryChanged)
public:
    enum Role { IdRole = Qt::UserRole + 1, ProviderRole, KindRole, TitleRole, SubtitleRole, IconRole, ValueRole,
                ProgressRole, ActiveRole, UrgencyRole, LevelRole, ActionsRole, OpenAppRole, UpdatedAtRole,
                // media, as islandcore's Card: position (ms at positionAt), duration (ms), playback rate
                PositionMsRole, DurationMsRole, RateRole, PositionAtRole,
                // approval: the input field it asks for (polkit password), who asked
                InputRole, RequesterRole,
                // a provider's own page data (agenda: the day's timeline; weather: now and the days ahead)
                DetailRole,
                // a list page's rows (notify, shelf, clip, quota)
                ItemsRole };

    explicit FixtureHub(QObject *parent = nullptr);
    bool load(const QString &dir); // false: no readable DIR/cards.json (the hub stays empty)

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QVariantMap top() const;
    int count() const { return int(rows_.size()); }
    double topLevel() const;
    QString scene() const { return scene_; }
    QStringList scenes() const { return sceneNames_; }
    QStringList compact() const { return compact_; }
    QStringList pages() const { return pages_; }
    void setPages(const QStringList &p) { if (p != pages_) { pages_ = p; emit pagesChanged(); } }
    bool pageHoverSwitch() const { return false; }
    int battery() const { return battery_; }
    void setBattery(int b) { if (b != battery_) { battery_ = b; emit batteryChanged(); } }

    Q_INVOKABLE void activate(const QString &id, const QString &action);
    Q_INVOKABLE void answer(const QString &id, const QString &text);
    Q_INVOKABLE void openApp(const QString &id);
    Q_INVOKABLE void setExpanded(bool expanded);
    Q_INVOKABLE void setScene(const QString &name);
    // dev: emit interrupt for the scene's urgency-3 card, as the reminder scheduler would
    Q_INVOKABLE void fireInterrupt();
    // dev: animate the voice card's level (only while it is in the scene); shots keep the fixture level
    void setLiveLevel(bool on) { liveLevel_ = on; syncLevelTimer(); }

signals:
    void topChanged();
    void countChanged();
    void sceneChanged();
    void compactChanged();
    void pagesChanged();
    void batteryChanged();
    void interrupt(const QVariantMap &card);
    void topLevelChanged();

private:
    QVariantMap rowMap(int row) const;
    void sortRows();
    void syncLevelTimer();
    void stepLevel();

    QList<QJsonObject> all_;
    QList<QJsonObject> rows_;
    QHash<QString, QStringList> sceneIds_;
    QStringList sceneNames_;
    QString scene_;
    // = islandcore Config::defaultCompact()
    QStringList compact_{QStringLiteral("approval"), QStringLiteral("otp"),   QStringLiteral("voice"),
                         QStringLiteral("reminder"), QStringLiteral("media"), QStringLiteral("progress"),
                         QStringLiteral("quota"),    QStringLiteral("notify")};
    // = islandcore Config::defaultPages()
    QStringList pages_{QStringLiteral("music"),   QStringLiteral("workbench"), QStringLiteral("focus"),
                       QStringLiteral("weather"), QStringLiteral("quota"),     QStringLiteral("stat"),
                       QStringLiteral("tray")};
    int battery_ = -1;
    QTimer levelTimer_;
    bool liveLevel_ = false;
    int levelStep_ = 0;
};

} // namespace island
