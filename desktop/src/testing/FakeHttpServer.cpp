#include "testing/FakeHttpServer.h"

#include <QTcpSocket>
#include <utility>

FakeHttpServer::FakeHttpServer(Handler handler) : m_handler(std::move(handler)) {
    m_server.listen(QHostAddress::LocalHost);
    connect(&m_server, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket* socket = m_server.nextPendingConnection()) {
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
            connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
                m_received.remove(socket);
                m_open.removeAll(socket);
                socket->deleteLater();
            });
        }
    });
}

QUrl FakeHttpServer::url(const QString& path) const {
    return QUrl(QString("http://127.0.0.1:%1%2").arg(m_server.serverPort()).arg(path));
}

void FakeHttpServer::push(const QByteArray& bytes) {
    for (QTcpSocket* socket : std::as_const(m_open))
        socket->write(bytes);
}

void FakeHttpServer::dropOpenConnections() {
    for (QTcpSocket* socket : QList(m_open))
        socket->disconnectFromHost();
}

void FakeHttpServer::read(QTcpSocket* socket) {
    QByteArray& received = m_received[socket];
    received += socket->readAll();
    const qsizetype headerEnd = received.indexOf("\r\n\r\n");
    if (headerEnd < 0)
        return;
    const QByteArray headers = received.first(headerEnd);
    qsizetype bodySize = 0;
    for (const QByteArray& line : headers.split('\n')) {
        if (line.toLower().startsWith("content-length:"))
            bodySize = line.sliced(15).trimmed().toLongLong();
    }
    if (received.size() < headerEnd + 4 + bodySize)
        return;

    const QList<QByteArray> requestLine = headers.first(headers.indexOf("\r\n")).split(' ');
    const FakeResponse response = m_handler({.method = requestLine[0],
                                             .url = QUrl::fromEncoded(requestLine[1]),
                                             .headers = headers,
                                             .body = received.sliced(headerEnd + 4)});
    received.clear();
    QByteArray head = "HTTP/1.1 " + QByteArray::number(response.status) + " X\r\n";
    if (response.keepOpen) {
        m_open.append(socket);
        socket->write(head + "Content-Type: text/event-stream\r\n\r\n" + response.body);
        return;
    }
    socket->write(head + "Content-Length: " + QByteArray::number(response.body.size()) +
                  "\r\nConnection: close\r\n\r\n" + response.body);
    socket->disconnectFromHost();
}
