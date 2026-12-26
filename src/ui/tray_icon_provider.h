// Image provider "tray": tray item icons, theme icons and the open menu's icon-data, from TrayModel::icon().
// Synchronous (Image.asynchronous false), so TrayModel is only touched on the GUI thread.
//   Image { source: "image://tray/t3/7"; sourceSize: Qt.size(44, 44) }   // item t3, revision 7
#pragma once

#include <QPointer>
#include <QQuickImageProvider>

#include "core/tray_model.h"

namespace island {

class TrayIconProvider : public QQuickImageProvider {
public:
    explicit TrayIconProvider(TrayModel *model);
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    QPointer<TrayModel> model_;
};

} // namespace island
