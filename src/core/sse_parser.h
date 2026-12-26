// Incremental text/event-stream parser: feed raw chunks, get complete events back
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace island {

struct SseEvent {
    QString event = QStringLiteral("message");
    QByteArray data;
    QString id;
};

class SseParser {
public:
    // Returns the events completed by this chunk; partial lines wait for the next one
    QList<SseEvent> feed(const QByteArray &chunk);
    void reset();

private:
    void takeLine(QByteArray line, QList<SseEvent> &out);

    QByteArray m_buffer;
    SseEvent m_current;
    bool m_hasData = false;
};

} // namespace island
