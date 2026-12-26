#include "ui/memory_report.h"

#include <QFile>
#include <QStringList>

namespace island {

QString memoryReport() {
    QFile f(QStringLiteral("/proc/self/status"));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    static const QStringList keys = {QStringLiteral("VmRSS"), QStringLiteral("RssAnon"), QStringLiteral("RssFile"),
                                     QStringLiteral("RssShmem"), QStringLiteral("VmHWM"), QStringLiteral("Threads")};
    QStringList out;
    for (const QByteArray &line : f.readAll().split('\n')) {
        const int colon = line.indexOf(':');
        if (colon < 0)
            continue;
        const QString key = QString::fromLatin1(line.left(colon));
        if (keys.contains(key))
            out << key + QLatin1Char(' ') + QString::fromLatin1(line.mid(colon + 1).simplified());
    }
    return out.join(QStringLiteral(", "));
}

} // namespace island
