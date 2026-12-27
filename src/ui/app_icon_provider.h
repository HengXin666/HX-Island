// Image provider "appicon": an application's own icon by its theme name (HX-Hako's hx-hako), for cards whose icon is
// "app:<name>" (src/core/icons.h). QIcon::fromTheme first, then <data dir>/icons/hicolor/<size>/apps/<name>.png|svg
// for every XDG data dir (~/.local/share first), which is where install.sh scripts put them when the theme
// engine is not Plasma's. A missing icon gives a null image, so CardIcon falls back to the provider's glyph.
// Synchronous and cached by the QML image cache; nothing is read until a card with such an icon is drawn.
//   Image { source: "image://appicon/hx-hako"; sourceSize: Qt.size(44, 44) }
#pragma once

#include <QQuickImageProvider>

namespace island {

class AppIconProvider : public QQuickImageProvider {
public:
    AppIconProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    // the file a theme name resolves to without the icon engine, empty when none (tests, fallback)
    static QString findIconFile(const QString &name);
};

} // namespace island
