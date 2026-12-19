#pragma once

#include "core/ChatModels.h"
#include "core/SseParser.h"

#include <QObject>
#include <QPointer>
#include <QTimer>

class ApiClient;
class QNetworkReply;

/// Receives new, edited and deleted messages live. Reconnects by itself and continues after the last change
/// it delivered.
class EventStream final : public QObject {
    Q_OBJECT

public:
    explicit EventStream(ApiClient& api, QObject* parent = nullptr);
    ~EventStream() override;
    Q_DISABLE_COPY_MOVE(EventStream)

    void start(qint64 sinceRevision);

signals:
    /// New or edited.
    void messageReceived(const Message& message);
    void messageDeleted(qint64 id, qint64 revision);
    void connectedChanged(bool connected);

private:
    void connectToServer();
    void read();
    void handleClosed();
    void setConnected(bool connected);

    ApiClient& m_api;
    QPointer<QNetworkReply> m_reply;
    SseParser m_parser;
    QTimer m_reconnect;
    /// Fires when even heartbeats stop, e.g. after the computer slept: the old connection is dead.
    QTimer m_silence;
    qint64 m_lastRevision = 0;
    int m_failures = 0;
    bool m_connected = false;
};
