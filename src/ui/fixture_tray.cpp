#include "ui/fixture_tray.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

namespace island {

DbusMenuLayout FixtureTray::layoutFromJson(const QJsonArray &nodes) {
    DbusMenuLayout root;
    for (const QJsonValue &v : nodes) {
        const QJsonObject o = v.toObject();
        DbusMenuLayout n = layoutFromJson(o.value(QStringLiteral("children")).toArray());
        n.id = o.value(QStringLiteral("id")).toInt();
        n.props = o.toVariantMap();
        n.props.remove(QStringLiteral("children"));
        n.props.remove(QStringLiteral("id"));
        root.children.append(n);
    }
    return root;
}

bool FixtureTray::load(const QString &dir) {
    QFile f(dir + QStringLiteral("/tray.json"));
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonArray items = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("items")).toArray();
    int n = 0;
    for (const QJsonValue &v : items) {
        const QJsonObject o = v.toObject();
        TrayItem it;
        it.key = QStringLiteral("t%1").arg(++n);
        it.id = o.value(QStringLiteral("id")).toString();
        it.title = o.value(QStringLiteral("title")).toString();
        it.look = o.value(QStringLiteral("look")).toString();
        it.program = o.value(QStringLiteral("program")).toString(); // what the owning process would be called
        it.status = o.value(QStringLiteral("status")).toString(QStringLiteral("Active"));
        // fixtures write the tooltip as "title\ntext"
        const QString tip = o.value(QStringLiteral("tooltip")).toString();
        it.tooltipTitle = tip.section(QLatin1Char('\n'), 0, 0);
        it.tooltipText = tip.section(QLatin1Char('\n'), 1);
        if (o.contains(QStringLiteral("menu"))) {
            it.menuPath = QStringLiteral("/MenuBar");
            menus_.insert(it.key, o.value(QStringLiteral("menu")).toArray());
        }
        model_->upsert(it);
    }
    model_->setHosting(true);
    return true;
}

void FixtureTray::click(const TrayItem &item, Click click, int x, int y) {
    qInfo("[fixtures] tray %s click %d at %d,%d", qPrintable(item.id), int(click), x, y);
}

void FixtureTray::scroll(const TrayItem &item, int delta, const QString &orientation) {
    qInfo("[fixtures] tray %s scroll %d %s", qPrintable(item.id), delta, qPrintable(orientation));
}

void FixtureTray::openMenu(const TrayItem &item) {
    model_->setMenu(item.key, layoutFromJson(menus_.value(item.key)));
}

void FixtureTray::menuEvent(const TrayItem &item, int id) {
    qInfo("[fixtures] tray %s menu item %d", qPrintable(item.id), id);
}

} // namespace island
