// Every icon the island can be handed draws something: the icons providers emit (src/core/icons.h), every card and
// action in fixtures/cards.json, and each provider's fallback glyph (qml/island.js providerGlyph) are Lucide names
// in HX-UI-Qt's bundled set, the island's own hx:face / hx:mic, pictures, or app:<theme icon> backed by a provider
// glyph. Also AppIconProvider: a theme icon in a hicolor dir loads, a missing one gives a null image (fallback)
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QImage>
#include <QtTest>

#include "core/icons.h"
#include "ui/app_icon_provider.h"

using namespace island;

namespace {

QString readFile(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

QSet<QString> lucideNames() {
    const QString s = readFile(QStringLiteral(HXUI_ICONS_QML));
    const auto m = QRegularExpression(QStringLiteral("names: \\[(.*?)\\]")).match(s);
    QSet<QString> out;
    auto it = QRegularExpression(QStringLiteral("\"([^\"]+)\"")).globalMatch(m.captured(1));
    while (it.hasNext())
        out.insert(it.next().captured(1));
    return out;
}

// island.js: const providerGlyph = { "hako": "hard-drive", ... }
QHash<QString, QString> providerGlyphs() {
    const QString s = readFile(QStringLiteral(ISLAND_SOURCE_DIR "/qml/island.js"));
    const auto block = QRegularExpression(QStringLiteral("const providerGlyph = \\{(.*?)\\}"),
                                          QRegularExpression::DotMatchesEverythingOption).match(s);
    QHash<QString, QString> out;
    auto it = QRegularExpression(QStringLiteral("\"([^\"]+)\":\\s*\"([^\"]+)\"")).globalMatch(block.captured(1));
    while (it.hasNext()) {
        const auto m = it.next();
        out.insert(m.captured(1), m.captured(2));
    }
    return out;
}

QString providerKey(const QString &provider) { // = island.js fallback()
    QString p = provider;
    p.remove(QRegularExpression(QStringLiteral("^dbus:")));
    return p.section(QRegularExpression(QStringLiteral("[/.]")), 0, 0);
}

} // namespace

class TestIcons : public QObject {
    Q_OBJECT
    QSet<QString> names;
    QHash<QString, QString> glyphs;

    bool drawable(const QString &icon) const {
        return icon == QLatin1String("hx:face") || icon == QLatin1String("hx:mic") ||
               QRegularExpression(QStringLiteral("^(file|qrc|https?|fixture):")).match(icon).hasMatch() ||
               names.contains(icon);
    }

private slots:
    void initTestCase() {
        names = lucideNames();
        glyphs = providerGlyphs();
        QVERIFY2(names.size() > 100, "HX-UI-Qt Icons.qml names not found");
        QVERIFY2(glyphs.size() >= 5, "island.js providerGlyph not found");
    }

    void providerGlyphsDraw() {
        for (auto it = glyphs.cbegin(); it != glyphs.cend(); ++it)
            QVERIFY2(drawable(it.value()), qPrintable(it.key() + QStringLiteral(" -> ") + it.value()));
    }

    void providerIconsDraw() {
        for (const QString &i : icon::all()) {
            if (i.startsWith(QLatin1String("app:")))
                continue; // backed by the provider glyph, checked with the fixtures below
            QVERIFY2(drawable(i), qPrintable(i));
        }
        QVERIFY(glyphs.contains(QStringLiteral("hako"))); // icon::hako is an app icon
    }

    void fixtureCardsDraw() {
        const auto doc = QJsonDocument::fromJson(readFile(QStringLiteral(ISLAND_SOURCE_DIR "/fixtures/cards.json")).toUtf8());
        const QJsonArray cards = doc.object().value(QLatin1String("cards")).toArray();
        QVERIFY(!cards.isEmpty());
        for (const auto &v : cards) {
            const QJsonObject c = v.toObject();
            const QString id = c.value(QLatin1String("id")).toString();
            const QString key = providerKey(c.value(QLatin1String("provider")).toString());
            const QString icon = c.value(QLatin1String("icon")).toString();
            // every provider kind in the fixtures has a glyph of its own
            QVERIFY2(glyphs.contains(key) && drawable(glyphs.value(key)), qPrintable(id + QStringLiteral(": provider ") + key));
            if (icon.startsWith(QLatin1String("app:")))
                continue;
            QVERIFY2(icon.isEmpty() || drawable(icon), qPrintable(id + QStringLiteral(": ") + icon));
            for (const auto &a : c.value(QLatin1String("actions")).toArray()) {
                const QString ai = a.toObject().value(QLatin1String("icon")).toString();
                QVERIFY2(ai.isEmpty() || drawable(ai), qPrintable(id + QStringLiteral(" action ") + ai));
            }
        }
    }

    void appIconProvider() {
        QTemporaryDir dir;
        QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/icons/hicolor/256x256/apps")));
        QImage px(64, 64, QImage::Format_ARGB32);
        px.fill(Qt::red);
        QVERIFY(px.save(dir.path() + QStringLiteral("/icons/hicolor/256x256/apps/hx-test-app.png")));
        qputenv("XDG_DATA_HOME", dir.path().toUtf8());
        qputenv("XDG_DATA_DIRS", dir.path().toUtf8());
        AppIconProvider p;
        QSize got;
        const QImage img = p.requestImage(QStringLiteral("hx-test-app"), &got, QSize(44, 44));
        QVERIFY(!img.isNull());
        QCOMPARE(got, QSize(44, 44));
        QVERIFY(p.requestImage(QStringLiteral("hx-no-such-app"), &got, QSize(44, 44)).isNull());
        QVERIFY(p.requestImage(QStringLiteral("../../etc/passwd"), &got, QSize(44, 44)).isNull());
    }
};

QTEST_MAIN(TestIcons)
#include "tst_icons.moc"
