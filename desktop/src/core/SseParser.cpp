#include "core/SseParser.h"

QList<SseEvent> SseParser::feed(const QByteArray& chunk) {
    QList<SseEvent> events;
    m_buffer += chunk;
    qsizetype start = 0;
    for (qsizetype end = m_buffer.indexOf('\n'); end >= 0; end = m_buffer.indexOf('\n', start)) {
        QByteArray line = m_buffer.sliced(start, end - start);
        start = end + 1;
        if (line.endsWith('\r'))
            line.chop(1);
        if (line.isEmpty()) {
            if (!m_current.data.isEmpty())
                events.append(m_current);
            m_current = {};
            continue;
        }
        const qsizetype colon = line.indexOf(':');
        const QByteArray field = colon < 0 ? line : line.first(colon);
        QByteArray value = colon < 0 ? QByteArray() : line.sliced(colon + 1);
        if (value.startsWith(' '))
            value.remove(0, 1);
        if (field == "event") {
            m_current.type = value;
        } else if (field == "data") {
            if (!m_current.data.isEmpty())
                m_current.data += '\n';
            m_current.data += value;
        }
    }
    m_buffer.remove(0, start);
    return events;
}
