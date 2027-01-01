// The window side's defaults (~/.config/HXLoLi/hx-island.conf absent): 岛仔's resident bar shows when idle (#118)
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include "ui/island_config.h"

using namespace island;

class TstIslandConfig : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;

private slots:
    void initTestCase() {
        QVERIFY(m_dir.isValid());
        qputenv("XDG_CONFIG_HOME", m_dir.path().toUtf8());
        QStandardPaths::setTestModeEnabled(false);
    }
    void residentBarOnByDefault() {
        QVERIFY(IslandConfig{}.alwaysShowPill);
        QVERIFY(!QFile::exists(m_dir.filePath(QStringLiteral("HXLoLi/hx-island.conf"))));
        QVERIFY(IslandConfig::load().alwaysShowPill); // no file: the bar shows when idle, as 岛仔
    }
    void explicitOffHides() {
        QDir().mkpath(m_dir.filePath(QStringLiteral("HXLoLi")));
        QFile f(m_dir.filePath(QStringLiteral("HXLoLi/hx-island.conf")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[island]\nalwaysShowPill=false\n");
        f.close();
        QVERIFY(!IslandConfig::load().alwaysShowPill);
    }
};

QTEST_GUILESS_MAIN(TstIslandConfig)
#include "tst_island_config.moc"
