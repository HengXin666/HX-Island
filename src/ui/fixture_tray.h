// FixtureTray: tray items and menus from DIR/tray.json for dev runs and shots, as the TrayBackend of a TrayModel.
// Items: { id, title, look ("brand:<slug>" | "glyph:<lucide>"), status, tooltip, menu: [dbusmenu-like nodes] }; a
// node is { id, label, type, "toggle-type", "toggle-state", enabled, visible, "children-display", shortcut,
// children }. Clicks are only logged
#pragma once

#include <QHash>
#include <QJsonArray>

#include "core/tray_model.h"

namespace island {

class FixtureTray : public TrayBackend {
public:
    explicit FixtureTray(TrayModel *model) : model_(model) { model_->setBackend(this); }
    bool load(const QString &dir);

    void click(const TrayItem &item, Click click, int x, int y) override;
    void scroll(const TrayItem &item, int delta, const QString &orientation) override;
    void openMenu(const TrayItem &item) override;
    void menuEvent(const TrayItem &item, int id) override;
    void menuAboutToShow(const TrayItem &, int) override {}
    void menuClosed(const TrayItem &) override {}

    static DbusMenuLayout layoutFromJson(const QJsonArray &nodes);

private:
    TrayModel *model_;
    QHash<QString, QJsonArray> menus_; // key -> menu nodes
};

} // namespace island
