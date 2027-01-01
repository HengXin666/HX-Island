// studio lyrics: the socket stays open, Studio writes, we read; a drop clears the lines
#include "studio_lyrics.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>

namespace island {

QVariantMap StudioLyricLines::toVariantMap() const {
    QVariantMap m{{QStringLiteral("prev"), prev}, {QStringLiteral("line"), line}, {QStringLiteral("next"), next}};
    if (!translation.isEmpty())
        m.insert(QStringLiteral("translation"), translation);
    return m;
}

StudioLyricLines StudioLyricLines::fromJson(const QByteArray &line) {
    const QJsonObject o = QJsonDocument::fromJson(line).object();
    const auto s = [&o](const char *k) { return o.value(QLatin1String(k)).toString().simplified(); };
    return {s("title"), s("prev"), s("line"), s("next"), s("translation")};
}

StudioLyrics::StudioLyrics(QString server, QObject *parent) : QObject(parent), m_server(std::move(server)) {}

StudioLyrics::~StudioLyrics() {
    if (m_socket)
        m_socket->disconnect(this);
}

void StudioLyrics::watch() {
    if (m_socket || m_unsupported || m_server.isEmpty())
        return;
    auto *s = new QLocalSocket(this);
    m_socket = s;
    m_heard = false;
    connect(s, &QLocalSocket::connected, this, [s] { s->write(QByteArrayLiteral("lyrics watch\n")); });
    connect(s, &QLocalSocket::readyRead, this, &StudioLyrics::read);
    connect(s, &QLocalSocket::disconnected, this, &StudioLyrics::dropped);
    connect(s, &QLocalSocket::errorOccurred, this, [this, s](QLocalSocket::LocalSocketError e) {
        // a hang-up is followed by disconnected; anything else (no Studio listening yet) ends this try now
        if (e == QLocalSocket::PeerClosedError)
            return;
        qInfo("[mpris] studio lyrics: %s", qPrintable(s->errorString()));
        dropped();
    });
    s->connectToServer(m_server);
}

void StudioLyrics::forget() {
    m_unsupported = false;
    if (QLocalSocket *s = m_socket) {
        m_socket = nullptr;
        s->disconnect(this);
        s->abort();
        s->deleteLater();
    }
    setLines({});
}

void StudioLyrics::read() {
    if (!m_socket)
        return;
    while (m_socket->canReadLine()) {
        const QByteArray line = m_socket->readLine().trimmed();
        if (line.isEmpty())
            continue;
        if (!m_heard)
            qInfo("[mpris] studio lyrics: watching");
        m_heard = true;
        setLines(StudioLyricLines::fromJson(line));
    }
}

void StudioLyrics::dropped() {
    QLocalSocket *s = m_socket;
    if (!s)
        return;
    m_socket = nullptr;
    s->disconnect(this);
    s->abort();
    s->deleteLater();
    // connected and hung up without a line: a Studio from before lyrics watch, which answers unknown commands so
    if (s->error() == QLocalSocket::PeerClosedError && !m_heard) {
        m_unsupported = true;
        qInfo("[mpris] studio lyrics: this Studio has no lyrics watch (older than 1.5.0)");
    }
    setLines({});
}

void StudioLyrics::setLines(const StudioLyricLines &l) {
    if (l == m_lines)
        return;
    m_lines = l;
    emit changed();
}

} // namespace island
