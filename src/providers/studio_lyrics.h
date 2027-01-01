// HXLoLi Studio's lyric lines: one "lyrics watch" connection to its single-instance socket, kept open while Studio is
// on the bus; Studio pushes a JSON line each time the sung line changes, so nothing here ticks
#pragma once

#include <QByteArray>
#include <QLocalSocket>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantMap>

namespace island {

// What Studio pushes: {title, prev, line, next, translation}; {} when it has no lyrics
struct StudioLyricLines {
    QString title;
    QString prev;
    QString line;
    QString next;
    QString translation;

    bool empty() const { return line.isEmpty() && next.isEmpty() && prev.isEmpty(); }
    bool operator==(const StudioLyricLines &) const = default;
    // card.detail.lyrics: {prev, line, next} and translation when there is one
    QVariantMap toVariantMap() const;
    static StudioLyricLines fromJson(const QByteArray &line);
};

class StudioLyrics : public QObject {
    Q_OBJECT
public:
    explicit StudioLyrics(QString server, QObject *parent = nullptr);
    ~StudioLyrics() override;

    void setServer(const QString &server) { m_server = server; }
    // Connects unless connected or connecting; a Studio that hung up without a word (older than lyrics watch) is
    // not asked again until forget()
    void watch();
    // Studio left the bus (or a new one came): drop the connection and the lines
    void forget();
    bool watching() const { return m_socket; }
    const StudioLyricLines &lines() const { return m_lines; }

signals:
    void changed();

private:
    void read();
    void dropped();
    void setLines(const StudioLyricLines &l);

    QString m_server;
    QPointer<QLocalSocket> m_socket;
    bool m_heard = false;       // this connection got at least one line
    bool m_unsupported = false; // the Studio on the bus does not know lyrics watch
    StudioLyricLines m_lines;
};

} // namespace island
