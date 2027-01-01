// PageFocus: which page the expanded island shows and which activity the compact pill shows, shared by every screen.
// The hub re-sorts its cards on every update (urgency, then updatedAt), so neither may follow the hub's order:
//   auto     nothing chosen: the pill shows the highest-ranked live activity and keeps it until a strictly higher
//            rank goes live (an equal one never takes over); opening shows what the pill showed
//   user     a page the user picked (tap, wheel, swipe): opening shows it again, the pill shows it while it is live
//   pinned   固定此页, kept in hx-island.conf [island] pinnedPage: opening always starts there, the pill shows it
// While open the page changes only by the user's hand, and the pages themselves are locked: `order` is the snapshot
// taken at opening, a card that goes live meanwhile waits for the next opening and a card that leaves keeps its spot
// (its page shows a stand-in). The order follows the cards again once the island has closed. When the shown card goes
// away another page stands in, and the user's page comes back if its card returns within kGraceMs (a player between
// two songs); after that the choice is dropped. Urgent cards never pass through here: IslandSurface draws them over the page (focus) and the page under
// them is untouched, so the island is back on the user's page when they are answered.
//   PageFocus { sync([{ id, rank }], ["tray"]); choose(id); pin(id); unpin(); setOpen(bool) } -> page, compact, order
#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <memory>

class QSettings;

namespace island {

struct PageEntry {
    QString id;
    int rank = -1; // island.js liveRank: >= 0 while a live activity (lower wins), else -1
    int slot = 99; // the page's place in the page order (island.js pagePos): the pager sorts by it, arrival breaks ties
};

// The rules above as a plain value, time passed in (tests drive it directly)
class PageSelection {
public:
    static constexpr qint64 kGraceMs = 3000;
    enum class Mode { Auto, User };

    // cards in the hub's order, then the pages that are always there (the tray drawer)
    void sync(const QList<PageEntry> &cards, const QStringList &extra, qint64 now);
    void choose(const QString &id, qint64 now);
    void setPinned(const QString &id, qint64 now);
    void setOpen(bool open, qint64 now);

    Mode mode() const { return m_mode; }
    QString chosen() const { return m_chosen; }
    QString pinned() const { return m_pinned; }
    bool open() const { return m_open; }
    QString page() const { return m_page; }       // the expanded page ("" when there is nothing to show)
    QString compact() const { return m_compact; } // the card in the pill ("" when nothing is live or pinned)
    QStringList order() const { return m_order; } // the pages in a stable order: arrival order, extras last

private:
    // a page that can be shown: in the (possibly locked) order and its card is here
    bool has(const QString &id) const { return m_order.contains(id) && (isCard(id) || m_extra.contains(id)); }
    void reorder();
    bool isCard(const QString &id) const { return m_rank.contains(id); }
    bool live(const QString &id) const { return m_rank.value(id, -1) >= 0; }
    QString autoCompact() const;
    QString openingPage() const;
    QString nearestTo(int slot) const;
    void rememberSlot();
    void settle(qint64 now);

    QList<PageEntry> m_cards;
    QHash<QString, int> m_rank;
    QHash<QString, int> m_slot;
    QStringList m_extra;
    QStringList m_order;
    Mode m_mode = Mode::Auto;
    QString m_chosen;
    qint64 m_chosenGoneAt = -1;
    QString m_pinned;
    bool m_open = false;
    QString m_page;
    int m_pageSlot = -1; // the page order slot of the page shown last: where the fallback looks when it goes away
    QString m_want; // open: the page the user is on (stays while a stand-in covers for its missing card)
    qint64 m_wantGoneAt = -1;
    QString m_compact;
};

class PageFocus : public QObject {
    Q_OBJECT
    // one signal each, sent only when that value moved; compactChanged comes from the event loop (apply())
    Q_PROPERTY(QString page READ page NOTIFY pageChanged)
    Q_PROPERTY(QString compact READ compact NOTIFY compactChanged)
    Q_PROPERTY(QStringList order READ order NOTIFY orderChanged)
    Q_PROPERTY(QString pinned READ pinned NOTIFY pinnedChanged)
public:
    // settingsFile empty: hx-island.conf in the user's config dir
    explicit PageFocus(QString settingsFile = {}, QObject *parent = nullptr);

    QString page() const { return m_sel.page(); }
    QString compact() const { return m_sel.compact(); }
    QStringList order() const { return m_sel.order(); }
    QString pinned() const { return m_sel.pinned(); }

    // cards: [{ id, rank }] in the hub's order
    Q_INVOKABLE void sync(const QVariantList &cards, const QStringList &extra);
    Q_INVOKABLE void choose(const QString &id);
    Q_INVOKABLE void pin(const QString &id);
    Q_INVOKABLE void unpin();
    Q_INVOKABLE void setOpen(bool open);
    Q_INVOKABLE void reset(); // screenshots: every shot starts with nothing chosen (the pin is kept)

signals:
    void pageChanged();
    void compactChanged();
    void orderChanged();
    void pinnedChanged();

private:
    template <typename F> void apply(F &&f);
    std::unique_ptr<QSettings> settings() const;
    void save() const;

    QString m_file;
    PageSelection m_sel;
    QList<PageEntry> m_cards;
    QStringList m_extra;
    bool m_compactPending = false;
};

} // namespace island
