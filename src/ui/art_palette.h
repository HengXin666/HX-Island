// ArtPalette: the album art's main colours for the ambient light and the song bars, softened so they tint rather
// than shout: the three most present hues of the cover (by area, weighted by how colourful each pixel is), each
// brought to a low saturation and a mid lightness. A grey cover gives its own grey, lifted. Remote or missing art
// gives an empty list (the caller falls back to the accent). Decoded at 32 px, cached per URL.
//   ArtPalette { colors("file:///a.jpg") } -> ["#c99a7e", "#7f93b8", "#b88aa4"]
#pragma once

#include <QColor>
#include <QHash>
#include <QImage>
#include <QList>
#include <QObject>
#include <QStringList>

namespace island {

QList<QColor> artPalette(const QImage &image, int count = 3);

class ArtPalette : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    // url: a card icon (file:, qrc:); returns `count` colours as "#rrggbb", or none
    Q_INVOKABLE QStringList colors(const QString &url);

private:
    QHash<QString, QStringList> m_cache;
};

} // namespace island
