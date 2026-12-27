// Music or video: what an MPRIS player is playing, so the island draws the right glyph and page. The track's own
// address decides first (file extension, then the site), then the player (a video player, a browser, a music player),
// else music.
//   isVideo({"mpv", "mpv", "mpv", "file:///v/a.mkv"}) -> true
#pragma once

#include <QString>

namespace island {

struct MediaHints {
    QString player;       // the bus name after org.mpris.MediaPlayer2., e.g. "firefox.instance_1_23"
    QString identity;     // Identity, e.g. "Mozilla Firefox"
    QString desktopEntry; // DesktopEntry, e.g. "firefox"
    QString url;          // xesam:url of the track, may be empty
};

bool isVideo(const MediaHints &h);

} // namespace island
