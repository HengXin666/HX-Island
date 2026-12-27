#include "ui/art_provider.h"

#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QUrl>
#include <QUrlQuery>

namespace island {

ArtProvider::ArtProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QImage ArtProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    const qsizetype q = id.lastIndexOf(QLatin1Char('?'));
    const QUrl url(QUrl::fromPercentEncoding(id.left(q).toUtf8()));
    const double r = q < 0 ? 0 : QUrlQuery(id.mid(q + 1)).queryItemValue(QStringLiteral("r")).toDouble();
    const QString path = url.scheme() == QLatin1String("qrc") ? QLatin1Char(':') + url.path()
                         : url.isLocalFile()                  ? url.toLocalFile()
                                                              : QString();
    const QSize want = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize : QSize(128, 128);
    QImageReader reader(path);
    reader.setAutoTransform(true);
    if (const QSize src = reader.size(); src.isValid()) {
        const QSize scaled = src.scaled(want, Qt::KeepAspectRatioByExpanding);
        reader.setScaledSize(scaled);
        reader.setScaledClipRect(QRect(QPoint((scaled.width() - want.width()) / 2, (scaled.height() - want.height()) / 2),
                                       want));
    }
    QImage img = reader.read();
    if (!img.isNull() && r > 0) {
        QImage out(img.size(), QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        QPainter p(&out);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        const qreal radius = r * qMin(out.width(), out.height());
        clip.addRoundedRect(QRectF(out.rect()), radius, radius);
        p.setClipPath(clip);
        p.drawImage(0, 0, img);
        p.end();
        img = out;
    }
    if (size)
        *size = img.size();
    return img;
}

} // namespace island
