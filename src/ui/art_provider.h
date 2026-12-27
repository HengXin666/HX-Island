// Image provider "art": a local picture (album art; file: or qrc:) decoded at the size it is drawn, cropped to a
// square (cover) and with rounded corners (r = radius / side). An 800 px cover then costs the 112 px image a 56 px
// icon needs on a 2x screen, not the whole decode for as long as the pill shows it. Cached by the QML image cache.
//   Image { source: "image://art/" + encodeURIComponent("file:///a.jpg") + "?r=0.2"; sourceSize: Qt.size(112, 112) }
#pragma once

#include <QQuickImageProvider>

namespace island {

class ArtProvider : public QQuickImageProvider {
public:
    ArtProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};

} // namespace island
