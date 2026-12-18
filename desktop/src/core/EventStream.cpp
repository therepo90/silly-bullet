#include "core/EventStream.h"

#include "core/ApiClient.h"
#include "core/ChatJson.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <algorithm>

using namespace std::chrono_literals;

namespace {
constexpr std::chrono::milliseconds kFirstReconnect = 1s;
constexpr std::chrono::milliseconds kMaxReconnect = 15s;
constexpr int kMaxDoublings = 4;
constexpr auto kSilence = 50s; // the server sends a heartbeat every 20 s
constexpr int kOk = 200;
} // namespace

EventStream::EventStream(ApiClient& api, QObject* parent) : QObject(parent), m_api(api) {
    m_reconnect.setSingleShot(true);
    m_silence.setSingleShot(true);
    m_silence.setInterval(kSilence);
    connect(&m_reconnect, &QTimer::timeout, this, &EventStream::connectToServer);
    connect(&m_silence, &QTimer::timeout, this, [this] {
        if (m_reply)
            m_reply->abort();
    });
}

EventStream::~EventStream() {
    if (!m_reply)
        return;
    m_reply->disconnect(this);
    m_reply->abort();
    m_reply->deleteLater();
}

void EventStream::start(qint64 afterId) {
    m_lastId = afterId;
    connectToServer();
}

void EventStream::connectToServer() {
    m_parser = {};
    m_reply = m_api.openEvents(m_lastId);
    connect(m_reply, &QNetworkReply::readyRead, this, &EventStream::read);
    connect(m_reply, &QNetworkReply::finished, this, &EventStream::handleClosed);
    m_silence.start();
}

void EventStream::read() {
    if (m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != kOk)
        return;
    m_silence.start();
    m_failures = 0;
    setConnected(true);
    for (const SseEvent& event : m_parser.feed(m_reply->readAll())) {
        if (event.type != "message")
            continue;
        const auto message = ChatJson::parseMessage(QJsonDocument::fromJson(event.data).object());
        if (!message) {
            qWarning("Skipped a malformed message from the server");
            continue;
        }
        m_lastId = std::max(m_lastId, message->id);
        emit messageReceived(*message);
    }
}

void EventStream::handleClosed() {
    m_silence.stop();
    m_reply->deleteLater();
    m_reply = nullptr;
    m_reconnect.start(std::min(kFirstReconnect * (1 << std::min(m_failures, kMaxDoublings)), kMaxReconnect));
    ++m_failures;
    setConnected(false);
}

void EventStream::setConnected(bool connected) {
    if (m_connected == connected)
        return;
    m_connected = connected;
    emit connectedChanged(connected);
}
