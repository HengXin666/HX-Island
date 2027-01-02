// PageRegistry: which of 岛仔's pages the island shows. A page is visible when it is on (config.json pages.enabled,
// settings 页面管理, over 岛仔's defaults), whether or not it has content yet (#174): a page with nothing of the
// user's own to show (docs/providers.md, "Pages with nothing to show") draws its empty state and the next step
// (添加待办 / 设置城市 / 连接日历). visiblePages is the one list the pager, the page dots and the expanded ring read;
// contentPages follows the hub's rows live. A QML context property "PageRegistry" on the engine (main.cpp).
//   PageRegistry.visiblePages   ["music", "weather", ...] in page order (pages.order over 岛仔's order)
//   PageRegistry.pages          [{ key, name, enabled, hasContent, visible }] for settings 页面管理
//   PageRegistry.nearestVisible(key)   where the island goes when the page it shows disappears
#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class QAbstractItemModel;

namespace island {

struct DaozaiPage {
    QString key;
    QString name;
    bool defaultOn = true; // daozai src/model.rs:575 visible_pages: 系统性能 off
};

// 岛仔's pages in its default order; the same table as qml/island.js daozaiPages (keep the two in step)
const QList<DaozaiPage> &daozaiPages();
// the owner's HX app a card comes from ("pxy", "idm", "tokei", "hako", "webx", "top"), "" for other cards
QString hxAppOf(const QVariantMap &card);
// the page a card feeds (island.js daozaiIndex), "" for cards 岛仔 has no page for (proxy, voice, approval, osd)
QString pageOfCard(const QVariantMap &card);
// does this card give its page something to show (the rules in docs/providers.md)
bool cardHasContent(const QString &page, const QVariantMap &card);
// the pages the cards give content to
QSet<QString> contentPages(const QVariantList &cards);
// pages.enabled over 岛仔's defaults (island.js pageOn)
bool pageEnabled(const QString &key, const QVariantMap &enabled);
// every page key in the island's order: pages.order first, the rest in 岛仔's order (island.js pagePos)
QStringList pageOrder(const QStringList &order);
// the pages that are on (content or not), in page order
QStringList visiblePages(const QVariantList &cards, const QVariantMap &enabled, const QStringList &order);
// key itself when visible; else the visible page nearest to it in the page order (the next one on a tie), "" when
// no page is visible
QString nearestVisible(const QString &key, const QStringList &visible, const QStringList &order);

class PageRegistry : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList visiblePages READ visiblePages NOTIFY visiblePagesChanged)
    Q_PROPERTY(QStringList contentPages READ contentPageList NOTIFY contentChanged)
    Q_PROPERTY(QVariantList pages READ pages NOTIFY pagesChanged)
public:
    explicit PageRegistry(QObject *parent = nullptr);

    // reads the hub's rows (any list model with the contract's roles) and its pagesEnabled / pagesOrder properties
    void setHub(QObject *hub);
    // or fed directly (tests, the settings window without a hub)
    void setCards(const QVariantList &cards);
    void setEnabled(const QVariantMap &enabled);
    void setOrder(const QStringList &order);

    QStringList visiblePages() const { return m_visible; }
    QStringList contentPageList() const;
    QVariantList pages() const;

    Q_INVOKABLE bool hasContent(const QString &key) const { return m_content.contains(key); }
    Q_INVOKABLE bool isVisible(const QString &key) const { return m_visible.contains(key); }
    Q_INVOKABLE QString nearestVisible(const QString &key) const;
    int modelReads() const { return m_reads; } // tests: how often the hub rows were re-read

signals:
    void visiblePagesChanged();
    void contentChanged();
    void pagesChanged();

private:
    void readModel();
    void recompute();

    QPointer<QAbstractItemModel> m_model;
    QVariantList m_cards;
    QVariantMap m_enabled;
    QStringList m_order;
    QSet<QString> m_content;
    QStringList m_visible;
    QSet<int> m_readRoles; // the hub roles readModel() reads: other roles' dataChanged (level, art, ...) is ignored
    QTimer m_reread;       // single shot: a burst of dataChanged in one event loop turn is one re-read
    int m_reads = 0;
};

} // namespace island
