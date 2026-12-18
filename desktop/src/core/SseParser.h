#pragma once

#include <QByteArray>
#include <QList>

struct SseEvent {
    QByteArray type;
    QByteArray data;
};

/// Cuts a server-sent events stream, arriving in arbitrary chunks, into events. Comments are skipped.
class SseParser final {
public:
    [[nodiscard]] QList<SseEvent> feed(const QByteArray& chunk);

private:
    QByteArray m_buffer;
    SseEvent m_current;
};
