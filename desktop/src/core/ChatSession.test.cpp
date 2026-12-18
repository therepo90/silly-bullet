#include "core/ChatSession.h"

#include "core/ApiClient.h"
#include "testing/FakeHttpServer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

class ChatSessionTest final : public QObject {
    Q_OBJECT

    QJsonArray m_messages;
    QStringList m_eventQueries;
    bool m_refuseMessages = false;
    std::unique_ptr<FakeHttpServer> m_server;
    std::unique_ptr<ApiClient> m_api;

    static QJsonObject message(int id, const QString& text, const QString& clientId) {
        return {{"id", id},           {"clientId", clientId}, {"deviceId", "d"},
                {"deviceName", "PC"}, {"text", text},         {"createdAt", "2026-12-18T10:00:00.000Z"}};
    }
    static QByteArray event(const QJsonObject& message) {
        return "event: message\ndata: " + QJsonDocument(message).toJson(QJsonDocument::Compact) + "\n\n";
    }

    FakeResponse handle(const FakeRequest& request) {
        if (request.url.path() == u"/api/events") {
            m_eventQueries.append(request.url.query());
            return {.body = ": connected\n\n", .keepOpen = true};
        }
        if (request.method == "POST") {
            if (m_refuseMessages)
                return {.status = 500, .body = R"({"error":"no"})"};
            const QJsonObject sent = QJsonDocument::fromJson(request.body).object();
            const QJsonObject saved = message(static_cast<int>(m_messages.size()) + 1,
                                              sent["text"].toString(), sent["clientId"].toString());
            m_messages.append(saved);
            m_server->push(event(saved)); // the stream brings it as well as the answer
            return {.status = 201, .body = QJsonDocument(QJsonObject{{"message", saved}}).toJson()};
        }
        return {.body = QJsonDocument(QJsonObject{{"messages", m_messages}}).toJson()};
    }

private slots:
    void init() {
        m_messages = {};
        m_eventQueries.clear();
        m_refuseMessages = false;
        m_server =
            std::make_unique<FakeHttpServer>([this](const FakeRequest& request) { return handle(request); });
        m_api = std::make_unique<ApiClient>(m_server->url());
    }

    void followsTheStreamFromTheLastMessageOfTheHistory() {
        m_messages = {message(4, "a", "1"), message(5, "b", "2")};
        ChatSession session(*m_api);
        QSignalSpy history(&session, &ChatSession::historyLoaded);
        session.start();
        QTRY_COMPARE(m_eventQueries, QStringList{"after=5"});
        QCOMPARE(history[0][0].value<QList<Message>>().size(), 2);
    }

    void showsASentMessageOnce() {
        ChatSession session(*m_api);
        QSignalSpy connected(&session, &ChatSession::connectedChanged);
        QSignalSpy received(&session, &ChatSession::messageReceived);
        QSignalSpy removed(&session, &ChatSession::outgoingRemoved);
        session.start();
        QVERIFY(connected.wait());
        session.sendText("hello");
        QTRY_COMPARE(received.size(), 1);
        QTest::qWait(30);
        QCOMPARE(received.size(), 1);
        QCOMPARE(removed.size(), 1);
    }

    void retriesWithTheSameIdSoNothingIsSentTwice() {
        m_refuseMessages = true;
        ChatSession session(*m_api);
        QSignalSpy changed(&session, &ChatSession::outgoingChanged);
        QSignalSpy received(&session, &ChatSession::messageReceived);
        session.sendText("hello");
        QTRY_COMPARE(changed.size(), 2);
        const auto failed = changed[1][0].value<Outgoing>();
        QCOMPARE(failed.error, "no");

        m_refuseMessages = false;
        session.retry(failed.clientId);
        QVERIFY(received.wait());
        QCOMPARE(received[0][0].value<Message>().clientId, failed.clientId);
    }

    void reconnectsAfterTheLastReceivedMessage() {
        ChatSession session(*m_api);
        QSignalSpy received(&session, &ChatSession::messageReceived);
        session.start();
        QTRY_COMPARE(m_server->openConnections(), 1);
        m_server->push(event(message(9, "live", "x")));
        QVERIFY(received.wait());
        m_server->dropOpenConnections();
        QTRY_COMPARE(m_eventQueries, (QStringList{"after=0", "after=9"}));
    }

    void reportsAnUnreadableFileAndSendsTheNextOne() {
        ChatSession session(*m_api);
        QSignalSpy changed(&session, &ChatSession::outgoingChanged);
        session.sendFile("/no/such/file");
        session.sendFile("/no/such/other");
        QTRY_COMPARE(changed.size(), 4); // each: added, failed
        QVERIFY(!changed[3][0].value<Outgoing>().error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(ChatSessionTest)
#include "ChatSession.test.moc"
