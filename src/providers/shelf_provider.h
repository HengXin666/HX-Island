// shelf provider: files dragged onto the island's top edge, kept as references in $XDG_DATA_HOME/hx-island/shelf.json.
// One card while the shelf holds something; nothing runs while idle (a file's presence is checked when the island
// opens). Actions take paths after the verb, one per line: open:, reveal:, remove:, and add: with a text/uri-list
#pragma once

#include <QDBusMessage>
#include <QHash>

#include "../core/config.h"
#include "../core/provider.h"
#include "shelf_store.h"

namespace island {

class ShelfProvider : public Provider {
    Q_OBJECT
public:
    ShelfProvider(const Config &cfg, QObject *parent = nullptr);
    explicit ShelfProvider(QString file, QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("shelf"); }
    QList<Card> cards() const override;
    void activate(const QString &cardId, const QString &actionId) override;
    void setExpanded(bool expanded) override;

    const QList<ShelfItem> &items() const { return m_items; }
    QString file() const { return m_file; }

    // org.freedesktop.FileManager1.ShowItems for paths: the file manager opens their folders with them selected
    static QDBusMessage showItemsMessage(const QStringList &paths);

private:
    void load();
    void save() const;
    bool restat(); // true when a file appeared or went missing
    void replace(QList<ShelfItem> next);

    QString m_file;
    QList<ShelfItem> m_items;
    QHash<QString, bool> m_exists;
    qint64 m_updatedAt = 0;
};

} // namespace island
