#include "ui/app_icon_provider.h"

#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QImageReader>
#include <QRegularExpression>
#include <QStandardPaths>

namespace island {

AppIconProvider::AppIconProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QString AppIconProvider::findIconFile(const QString &name) {
    static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9._-]+$"));
    if (!safe.match(name).hasMatch())
        return {};
    static const char *const sizes[] = {"scalable", "512x512", "256x256", "128x128", "96x96", "64x64", "48x48"};
    for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        for (const char *sz : sizes) {
            for (const char *ext : {".png", ".svg"}) {
                const QString f = dir + QStringLiteral("/icons/hicolor/") + QLatin1String(sz) + QStringLiteral("/apps/") +
                                  name + QLatin1String(ext);
                if (QFileInfo::exists(f))
                    return f;
            }
        }
        const QString pix = dir + QStringLiteral("/pixmaps/") + name + QStringLiteral(".png");
        if (QFileInfo::exists(pix))
            return pix;
    }
    return {};
}

QImage AppIconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    const QSize want = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize : QSize(64, 64);
    QImage img;
    const QIcon themed = QIcon::fromTheme(id);
    if (!themed.isNull())
        img = themed.pixmap(want).toImage();
    if (img.isNull()) {
        const QString file = findIconFile(id);
        if (!file.isEmpty()) {
            QImageReader r(file);
            if (r.size().isValid())
                r.setScaledSize(r.size().scaled(want, Qt::KeepAspectRatio));
            img = r.read();
        }
    }
    if (size)
        *size = img.size();
    return img;
}

} // namespace island
