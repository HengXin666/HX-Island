#include "ui/page_focus.h"

#include <algorithm>
#include <cstdlib>

#include <QDateTime>
#include <QSettings>

namespace island {

void PageSelection::sync(const QList<PageEntry> &cards, const QStringList &extra, qint64 now) {
    m_cards = cards;
    m_extra = extra;
    m_rank.clear();
    m_slot.clear();
    for (const auto &c : cards) {
        m_rank.insert(c.id, c.rank);
        m_slot.insert(c.id, c.slot);
    }
    if (!m_open)
        reorder();
    settle(now);
}

// arrival order: pages already there keep their place, new cards after them, the extras last
void PageSelection::reorder() {
    QStringList order;
    for (const auto &id : std::as_const(m_order))
        if (m_rank.contains(id))
            order.append(id);
    for (const auto &c : std::as_const(m_cards))
        if (!order.contains(c.id))
            order.append(c.id);
    for (const auto &id : std::as_const(m_extra))
        if (!order.contains(id))
            order.append(id);
    // 岛仔's page order (daozai src/model.rs:575 page_order): by slot, extras (the tray) last, arrival breaks ties
    std::stable_sort(order.begin(), order.end(), [this](const QString &a, const QString &b) {
        return m_slot.value(a, 1000) < m_slot.value(b, 1000);
    });
    m_order = order;
}

void PageSelection::choose(const QString &id, qint64 now) {
    if (!has(id))
        return;
    m_mode = Mode::User;
    m_chosen = id;
    m_chosenGoneAt = -1;
    if (m_open) {
        m_page = id;
        m_want = id;
        m_wantGoneAt = -1;
    }
    settle(now);
}

void PageSelection::setPinned(const QString &id, qint64 now) {
    m_pinned = id;
    settle(now);
}

void PageSelection::setOpen(bool open, qint64 now) {
    if (m_open == open)
        return;
    m_open = open;
    if (open) {
        m_page = openingPage();
        m_want = m_page;
        m_wantGoneAt = -1;
    } else {
        m_want.clear();
        reorder(); // what arrived or left while open takes effect now
    }
    settle(now);
}

QString PageSelection::autoCompact() const {
    QString best;
    int bestRank = -1;
    for (const auto &c : m_cards)
        if (c.rank >= 0 && (bestRank < 0 || c.rank < bestRank)) {
            best = c.id;
            bestRank = c.rank;
        }
    // the activity already in the pill stays unless a strictly higher rank went live
    if (live(m_compact) && m_rank.value(m_compact) <= bestRank)
        return m_compact;
    return best;
}

QString PageSelection::openingPage() const {
    if (has(m_pinned))
        return m_pinned;
    if (m_mode == Mode::User && has(m_chosen))
        return m_chosen;
    if (has(m_compact))
        return m_compact;
    for (const auto &id : m_order)
        if (has(id))
            return id;
    return {};
}

// the page nearest to page slot `slot` in the page order, the later one on a tie; pages with no slot (extras) last
QString PageSelection::nearestTo(int slot) const {
    QString best;
    int bestD = -1, bestSlot = -1;
    for (const auto &id : m_order) {
        if (!has(id) || !m_slot.contains(id))
            continue;
        const int s = m_slot.value(id), d = std::abs(s - slot);
        if (bestD < 0 || d < bestD || (d == bestD && s > bestSlot)) {
            best = id;
            bestD = d;
            bestSlot = s;
        }
    }
    return best;
}

void PageSelection::settle(qint64 now) {
    // a chosen page whose card is gone longer than the grace is no longer a choice
    if (m_mode == Mode::User) {
        if (has(m_chosen))
            m_chosenGoneAt = -1;
        else if (m_chosenGoneAt < 0)
            m_chosenGoneAt = now;
        else if (now - m_chosenGoneAt > kGraceMs) {
            m_mode = Mode::Auto;
            m_chosen.clear();
            m_chosenGoneAt = -1;
        }
    }

    if (isCard(m_pinned))
        m_compact = m_pinned;
    else if (m_mode == Mode::User && live(m_chosen))
        m_compact = m_chosen;
    else
        m_compact = autoCompact();

    if (!m_open) {
        m_page = openingPage();
        rememberSlot();
        return;
    }
    // open: the page the user is on stays; a stand-in only while its card is missing, the page back when it returns
    if (has(m_want)) {
        m_wantGoneAt = -1;
        m_page = m_want;
        rememberSlot();
        return;
    }
    if (!m_want.isEmpty()) {
        if (m_wantGoneAt < 0)
            m_wantGoneAt = now;
        else if (now - m_wantGoneAt > kGraceMs)
            m_want.clear();
    }
    if (!has(m_page)) {
        // the page went away under the user (its card left, or it has nothing to show any more): the nearest page
        const QString near = m_pageSlot >= 0 ? nearestTo(m_pageSlot) : QString();
        m_page = near.isEmpty() ? openingPage() : near;
        if (m_want.isEmpty())
            m_want = m_page;
    }
    rememberSlot();
}

void PageSelection::rememberSlot() {
    if (m_slot.contains(m_page))
        m_pageSlot = m_slot.value(m_page);
}

PageFocus::PageFocus(QString settingsFile, QObject *parent) : QObject(parent), m_file(std::move(settingsFile)) {
    m_sel.setPinned(settings()->value(QStringLiteral("island/pinnedPage")).toString(), QDateTime::currentMSecsSinceEpoch());
}

std::unique_ptr<QSettings> PageFocus::settings() const {
    if (m_file.isEmpty())
        return std::make_unique<QSettings>(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("HXLoLi"),
                                           QStringLiteral("hx-island"));
    return std::make_unique<QSettings>(m_file, QSettings::IniFormat);
}

template <typename F> void PageFocus::apply(F &&f) {
    const PageSelection before = m_sel;
    f(QDateTime::currentMSecsSinceEpoch());
    // all values are set before the first signal, so a handler sees one consistent state
    if (before.order() != m_sel.order())
        emit orderChanged();
    if (before.pinned() != m_sel.pinned())
        emit pinnedChanged();
    if (before.page() != m_sel.page())
        emit pageChanged();
    // from the event loop, once: IslandSurface decides whether it is open from the pill's card and calls setOpen when
    // that changes, so announcing it from inside setOpen can re-enter that decision (a binding loop on `shown`)
    if (before.compact() != m_sel.compact() && !m_compactPending) {
        m_compactPending = true;
        QMetaObject::invokeMethod(this, [this] {
            m_compactPending = false;
            emit compactChanged();
        }, Qt::QueuedConnection);
    }
}

void PageFocus::sync(const QVariantList &cards, const QStringList &extra) {
    QList<PageEntry> entries;
    entries.reserve(cards.size());
    for (const auto &v : cards) {
        const QVariantMap m = v.toMap();
        entries.append({m.value(QStringLiteral("id")).toString(), m.value(QStringLiteral("rank"), -1).toInt(),
                        m.value(QStringLiteral("slot"), 99).toInt()});
    }
    m_cards = entries;
    m_extra = extra;
    apply([&](qint64 now) { m_sel.sync(m_cards, m_extra, now); });
}

void PageFocus::choose(const QString &id) {
    apply([&](qint64 now) { m_sel.choose(id, now); });
}

void PageFocus::pin(const QString &id) {
    apply([&](qint64 now) { m_sel.setPinned(id, now); });
    save();
}

void PageFocus::unpin() { pin({}); }

void PageFocus::setOpen(bool open) {
    apply([&](qint64 now) { m_sel.setOpen(open, now); });
}

void PageFocus::reset() {
    const QString pinned = m_sel.pinned();
    apply([&](qint64 now) {
        m_sel = PageSelection();
        m_sel.setPinned(pinned, now);
        m_sel.sync(m_cards, m_extra, now);
    });
}

void PageFocus::save() const {
    const auto s = settings();
    if (m_sel.pinned().isEmpty())
        s->remove(QStringLiteral("island/pinnedPage"));
    else
        s->setValue(QStringLiteral("island/pinnedPage"), m_sel.pinned());
    qInfo("[page] pinned %s", qPrintable(m_sel.pinned().isEmpty() ? QStringLiteral("(none)") : m_sel.pinned()));
}

} // namespace island
