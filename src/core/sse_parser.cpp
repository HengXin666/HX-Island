// text/event-stream line protocol (WHATWG HTML 9.2.6), only what hx-pxyd sends plus id
#include "sse_parser.h"

namespace island {

QList<SseEvent> SseParser::feed(const QByteArray &chunk) {
    QList<SseEvent> out;
    m_buffer.append(chunk);
    qsizetype start = 0;
    for (;;) {
        const qsizetype nl = m_buffer.indexOf('\n', start);
        if (nl < 0)
            break;
        QByteArray line = m_buffer.mid(start, nl - start);
        if (line.endsWith('\r'))
            line.chop(1);
        takeLine(std::move(line), out);
        start = nl + 1;
    }
    m_buffer.remove(0, start);
    return out;
}

void SseParser::reset() {
    m_buffer.clear();
    m_current = SseEvent{};
    m_hasData = false;
}

void SseParser::takeLine(QByteArray line, QList<SseEvent> &out) {
    if (line.isEmpty()) {
        if (m_hasData)
            out.append(m_current);
        m_current = SseEvent{};
        m_hasData = false;
        return;
    }
    if (line.startsWith(':'))
        return;
    const qsizetype colon = line.indexOf(':');
    QByteArray field = colon < 0 ? line : line.left(colon);
    QByteArray value = colon < 0 ? QByteArray() : line.mid(colon + 1);
    if (value.startsWith(' '))
        value.remove(0, 1);
    if (field == "event") {
        m_current.event = QString::fromUtf8(value);
    } else if (field == "data") {
        if (m_hasData)
            m_current.data.append('\n');
        m_current.data.append(value);
        m_hasData = true;
    } else if (field == "id") {
        m_current.id = QString::fromUtf8(value);
    }
}

} // namespace island
