// Small helpers for talking to loopback daemons with Qt Network
#pragma once

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QString>
#include <QUrl>

namespace island {

// A manager that never goes through a proxy: hx-pxy points the desktop proxy at itself
QNetworkAccessManager *makeLocalNam(QObject *parent);
// Bearer request with a transfer timeout; timeoutMs 0 means none (streams)
QNetworkRequest localRequest(const QUrl &url, const QString &token, int timeoutMs = 5000);
// First line of the file, trimmed; empty when unreadable
QString readTokenFile(const QString &path);

} // namespace island
