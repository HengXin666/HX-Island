#include "media_kind.h"

#include <QFileInfo>
#include <QStringList>
#include <QUrl>

namespace island {

namespace {

const QStringList kVideoExt{"mp4", "m4v", "mkv", "webm", "avi", "mov", "flv", "wmv", "mpg", "mpeg", "ts", "m2ts",
                            "3gp", "ogv", "rmvb", "vob"};
const QStringList kMusicExt{"mp3", "flac", "ogg", "oga", "opus", "m4a", "aac", "wav", "ape", "wv", "alac", "aiff",
                            "aif", "dsf", "dff", "mka", "wma", "tta", "mid", "midi"};
// checked before the video sites, so music.youtube.com stays music
const QStringList kMusicHosts{"music.youtube.com", "music.163.com", "y.qq.com", "open.spotify.com", "soundcloud.com",
                              "music.apple.com", "bandcamp.com", "kugou.com", "kuwo.cn", "music.migu.cn",
                              "tidal.com", "deezer.com"};
const QStringList kVideoHosts{"youtube.com", "youtu.be", "bilibili.com", "b23.tv", "twitch.tv", "netflix.com",
                              "vimeo.com", "iqiyi.com", "youku.com", "v.qq.com", "douyin.com", "nicovideo.jp",
                              "primevideo.com", "disneyplus.com", "hulu.com", "crunchyroll.com", "acfun.cn",
                              "mgtv.com", "dailymotion.com"};
// player names, lower case, matched against the bus name, identity and desktop entry
const QStringList kVideoPlayers{"mpv", "vlc", "celluloid", "totem", "haruna", "smplayer", "mplayer", "dragon",
                                "showtime", "clapper", "kodi", "hx-miru", "hx_miru", "hxmiru", "miru", "iina",
                                "parole", "xplayer", "glide", "io.github.celluloid", "jellyfin", "stremio",
                                "freetube", "plex"};
const QStringList kBrowsers{"firefox", "chromium", "chrome", "brave", "edge", "vivaldi", "opera", "librewolf",
                            "zen", "floorp", "plasma-browser-integration", "falkon", "epiphany", "qutebrowser"};

bool hostIn(const QString &host, const QStringList &list) {
    for (const QString &h : list)
        if (host == h || host.endsWith(QLatin1Char('.') + h))
            return true;
    return false;
}

// a name matches when one of the player's words is it ("org.mpris.MediaPlayer2.mpv.instance123" has "mpv")
bool named(const MediaHints &h, const QStringList &names) {
    for (const QString &field : {h.player, h.identity, h.desktopEntry}) {
        const QString f = field.toLower();
        for (const QString &n : names)
            if (f == n || f.startsWith(n + QLatin1Char('.')) || f.startsWith(n + QLatin1Char(' ')) ||
                f.endsWith(QLatin1Char('.') + n) || f.endsWith(QLatin1Char(' ') + n))
                return true;
    }
    return false;
}

} // namespace

bool isVideo(const MediaHints &h) {
    const QUrl url(h.url);
    if (url.isValid() && !h.url.isEmpty()) {
        const QString ext = QFileInfo(url.path()).suffix().toLower();
        if (kVideoExt.contains(ext))
            return true;
        if (kMusicExt.contains(ext))
            return false;
        const QString host = url.host().toLower();
        if (!host.isEmpty()) {
            if (hostIn(host, kMusicHosts))
                return false;
            if (hostIn(host, kVideoHosts))
                return true;
        }
    }
    // a page in a browser with no site we know: most of what browsers play is video
    return named(h, kVideoPlayers) || named(h, kBrowsers);
}

} // namespace island
