#include "shelf_provider.h"

#include <QDBusConnection>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QSaveFile>

#include "../core/icons.h"

#include <algorithm>

namespace island {

namespace {

const QString kCardId = QStringLiteral("shelf/files");

// a Lucide glyph for the file's kind (icon::shelfFiles: folder, image, file-music, film, file-text, file)
QString glyphFor(const QFileInfo &fi, const QString &mime) {
    const QStringList &g = icon::shelfFiles;
    if (fi.isDir())
        return g.at(0);
    static const QStringList kinds{QStringLiteral("image/"), QStringLiteral("audio/"), QStringLiteral("video/"),
                                   QStringLiteral("text/")};
    for (int i = 0; i < kinds.size(); ++i)
        if (mime.startsWith(kinds.at(i)))
            return g.at(i + 1);
    return g.last();
}

// the tile's picture, CardIcon candidates in order: the image itself (thumbnail), the icon theme's mime icon, the glyph
QString artFor(const QFileInfo &fi, const QMimeType &mime, bool exists, const QString &glyph) {
    QStringList art;
    if (exists && mime.name().startsWith(QLatin1String("image/")) && !mime.name().contains(QLatin1String("svg")))
        art.append(QUrl::fromLocalFile(fi.absoluteFilePath()).toString(QUrl::FullyEncoded));
    const QString themed = fi.isDir() ? QStringLiteral("folder") : mime.iconName();
    if (!themed.isEmpty())
        art.append(QStringLiteral("app:") + themed);
    art.append(glyph);
    return art.join(QLatin1Char('|'));
}

QString homeShort(const QString &path) {
    const QString home = QDir::homePath();
    if (path == home)
        return QStringLiteral("~");
    return path.startsWith(home + QLatin1Char('/')) ? QStringLiteral("~") + path.mid(home.size()) : path;
}

} // namespace

ShelfProvider::ShelfProvider(const Config &cfg, QObject *parent)
    : ShelfProvider(expandPath(cfg.string(QStringLiteral("shelf"), QStringLiteral("file"),
                                          QStringLiteral("$XDG_DATA_HOME/hx-island/shelf.json"))),
                    parent) {}

ShelfProvider::ShelfProvider(QString file, QObject *parent) : Provider(parent), m_file(std::move(file)) { load(); }

void ShelfProvider::load() {
    QFile f(m_file);
    if (f.open(QIODevice::ReadOnly))
        m_items = parseShelf(f.readAll());
    m_updatedAt = m_items.isEmpty() ? 0 : m_items.first().addedAt;
    restat();
}

void ShelfProvider::save() const {
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    QSaveFile f(m_file);
    if (!f.open(QIODevice::WriteOnly)) {
        qWarning("[shelf] cannot write %s", qPrintable(m_file));
        return;
    }
    f.write(serializeShelf(m_items));
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    f.commit();
}

bool ShelfProvider::restat() {
    QHash<QString, bool> next;
    for (const ShelfItem &i : std::as_const(m_items))
        next.insert(i.path, QFileInfo::exists(i.path));
    const bool changed = next != m_exists;
    m_exists = next;
    return changed;
}

void ShelfProvider::setExpanded(bool expanded) {
    if (expanded && restat()) // a file moved or deleted since it was dropped shows as missing
        emit cardsChanged();
}

void ShelfProvider::replace(QList<ShelfItem> next) {
    if (next == m_items)
        return;
    m_items = std::move(next);
    m_updatedAt = nowMs();
    save();
    restat();
    emit cardsChanged();
}

QDBusMessage ShelfProvider::showItemsMessage(const QStringList &paths) {
    QStringList uris;
    for (const QString &p : paths)
        uris.append(QUrl::fromLocalFile(p).toString(QUrl::FullyEncoded));
    QDBusMessage m = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.FileManager1"), QStringLiteral("/org/freedesktop/FileManager1"),
        QStringLiteral("org.freedesktop.FileManager1"), QStringLiteral("ShowItems"));
    m.setArguments({uris, QString()});
    return m;
}

void ShelfProvider::activate(const QString &cardId, const QString &actionId) {
    if (cardId != kCardId)
        return;
    const QString verb = actionId.section(QLatin1Char(':'), 0, 0);
    const QString rest = actionId.section(QLatin1Char(':'), 1);
    if (verb == QLatin1String("add")) {
        replace(addToShelf(m_items, parseUriList(rest), nowMs()));
        return;
    }
    if (verb == QLatin1String("clear")) {
        replace({});
        return;
    }
    // only paths on the shelf: an action never reaches a file the user did not put here
    QStringList paths;
    for (const QString &p : rest.split(QLatin1Char('\n'), Qt::SkipEmptyParts))
        if (std::any_of(m_items.begin(), m_items.end(), [&](const ShelfItem &i) { return i.path == p; }))
            paths.append(p);
    if (paths.isEmpty())
        return;
    if (verb == QLatin1String("remove")) {
        replace(removeFromShelf(m_items, paths)); // the reference only: the file stays where it is
    } else if (verb == QLatin1String("open")) {
        for (const QString &p : std::as_const(paths))
            QDesktopServices::openUrl(QUrl::fromLocalFile(p));
    } else if (verb == QLatin1String("reveal")) {
        QDBusConnection::sessionBus().call(showItemsMessage(paths), QDBus::NoBlock);
    }
}

QList<Card> ShelfProvider::cards() const {
    if (m_items.isEmpty())
        return {};
    Card c;
    c.id = kCardId;
    c.provider = id();
    c.kind = QStringLiteral("shelf");
    c.title = QStringLiteral("置物架");
    c.subtitle = QStringLiteral("拖到别的 APP, 或打开, 定位");
    c.icon = icon::shelf;
    c.value = QStringLiteral("%1 个文件").arg(m_items.size());
    c.active = true;
    c.updatedAt = m_updatedAt;
    const QMimeDatabase db;
    for (const ShelfItem &i : m_items) {
        const QFileInfo fi(i.path);
        const bool exists = m_exists.value(i.path, true);
        const QMimeType mime = db.mimeTypeForFile(fi, QMimeDatabase::MatchExtension);
        const QString glyph = glyphFor(fi, mime.name());
        c.items.append(QVariantMap{{QStringLiteral("key"), i.path},
                                   {QStringLiteral("name"), fi.fileName().isEmpty() ? i.path : fi.fileName()},
                                   {QStringLiteral("dir"), homeShort(fi.absolutePath())},
                                   {QStringLiteral("url"), QUrl::fromLocalFile(i.path).toString(QUrl::FullyEncoded)},
                                   {QStringLiteral("exists"), exists},
                                   {QStringLiteral("icon"), glyph},
                                   {QStringLiteral("art"), artFor(fi, mime, exists, glyph)},
                                   {QStringLiteral("ext"), fi.isDir() ? QString() : fi.suffix().left(4).toUpper()},
                                   {QStringLiteral("size"), !exists || fi.isDir() ? qint64(-1) : fi.size()},
                                   {QStringLiteral("addedAt"), i.addedAt}});
    }
    return {c};
}

} // namespace island
