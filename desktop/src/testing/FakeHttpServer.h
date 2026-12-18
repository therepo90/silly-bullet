#pragma once

#include <QHash>
#include <QObject>
#include <QTcpServer>
#include <QUrl>
#include <functional>

class QTcpSocket;

struct FakeRequest {
    QByteArray method;
    QUrl url;
    QByteArray headers;
    QByteArray body;
};

struct FakeResponse {
    int status = 200;
    QByteArray body;
    /// Leaves the connection open, as an event stream does.
    bool keepOpen = false;
};

/// A tiny HTTP server on a random loopback port, answering from a function.
class FakeHttpServer final : public QObject {
    Q_OBJECT

public:
    using Handler = std::function<FakeResponse(const FakeRequest&)>;

    explicit FakeHttpServer(Handler handler);

    QUrl url(const QString& path = {}) const;
    /// Writes to every connection left open.
    void push(const QByteArray& bytes);
    qsizetype openConnections() const { return m_open.size(); }
    void dropOpenConnections();

private:
    void read(QTcpSocket* socket);

    Handler m_handler;
    QHash<QTcpSocket*, QByteArray> m_received;
    QList<QTcpSocket*> m_open;
    /// Last, so that it dies first: closing its sockets still uses the members above.
    QTcpServer m_server;
};
