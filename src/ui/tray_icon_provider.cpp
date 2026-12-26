#include "ui/tray_icon_provider.h"

namespace island {

TrayIconProvider::TrayIconProvider(TrayModel *model) : QQuickImageProvider(QQuickImageProvider::Image), model_(model) {}

QImage TrayIconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    const int px = requestedSize.width() > 0 ? requestedSize.width() : 44;
    QImage img = model_ ? model_->icon(id.section(QLatin1Char('?'), 0, 0), px) : QImage();
    if (img.isNull()) {
        img = QImage(px, px, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
    }
    if (size)
        *size = img.size();
    return img;
}

} // namespace island
