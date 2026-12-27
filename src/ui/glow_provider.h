// Image provider "glow": the soft halo of a rounded rectangle in one colour, drawn once and stretched as a nine-patch
// (BorderImage, border = r + x sideways, r + y up and down) to any island size, so the ambient light never repaints a
// halo per frame. Inside the shape it is filled (the black island covers it), outside it falls off over x px sideways
// and y px up and down, so it fits a surface with little room below the pill.
//   BorderImage { source: "image://glow/ffb070?r=18&x=16&y=6"; border { left: 34; right: 34; top: 24; bottom: 24 } }
#pragma once

#include <QQuickImageProvider>

namespace island {

class GlowProvider : public QQuickImageProvider {
public:
    GlowProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};

// the halo itself: 2 (r + bleedX) + 2 by 2 (r + bleedY) + 2 px, premultiplied
QImage glowImage(const QColor &color, int radius, int bleedX, int bleedY);

} // namespace island
