// Loopback HTTP helpers
#include "http.h"

#include <QFile>
#include <QNetworkProxy>

#include "config.h"

namespace island {

QNetworkAccessManager *makeLocalNam(QObject *parent) {
    auto *nam = new QNetworkAccessManager(parent);
    nam->setProxy(QNetworkProxy::NoProxy);
    return nam;
}

QNetworkRequest localRequest(const QUrl &url, const QString &token, int timeoutMs) {
    QNetworkRequest req(url);
    if (!token.isEmpty())
        req.setRawHeader("Authorization", "Bearer " + token.toUtf8());
    req.setTransferTimeout(timeoutMs);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    return req;
}

QString readTokenFile(const QString &path) {
    QFile f(expandPath(path));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readLine()).trimmed();
}

} // namespace island
