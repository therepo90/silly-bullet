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
    int m_revision = 0;
    std::unique_ptr<FakeHttpServer> m_server;
    std::unique_ptr<ApiClient> m_api;

    static QJsonObject message(int id, const QString& text, const QString& clientId, int revision = 0) {
        return {{"id", id},
                {"revision", revision == 0 ? id : revision},
                {"clientId", clientId},
                {"deviceId", "d"},
                {"deviceName", "PC"},
                {"text", text},
                {"createdAt", "2026-12-18T10:00:00.000Z"}};
    }
    static QByteArray event(const QJsonObject& message) {
        return "event: message\ndata: " + QJsonDocument(message).toJson(QJsonDocument::Compact) + "\n\n";
    }

    FakeResponse handle(const FakeRequest& request) {
        if (request.url.path() == u"/api/events") {
            m_eventQueries.append(request.url.query());
            return {.body = ": connected\n\n", .keepOpen = true};
        }
        if (request.method == "PATCH") {
            if (m_refuseMessages)
                return {.status = 404, .body = R"({"error":"gone"})"};
            const QString text = QJsonDocument::fromJson(request.body)["text"].toString();
            return {.body = QJsonDocument(QJsonObject{{"message", message(1, text, "1", 20)}}).toJson()};
        }
        if (request.method == "DELETE")
            return {.body = R"({"id":1,"revision":21})"};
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
        return {.body =
                    QJsonDocument(QJsonObject{{"messages", m_messages}, {"revision", m_revision}}).toJson()};
    }

private slots:
    void init() {
        m_messages = {};
        m_eventQueries.clear();
        m_refuseMessages = false;
        m_revision = 0;
        m_server =
            std::make_unique<FakeHttpServer>([this](const FakeRequest& request) { return handle(request); });
        m_api = std::make_unique<ApiClient>(m_server->url());
    }

    void followsTheStreamFromTheRevisionOfTheHistory() {
        m_messages = {message(4, "a", "1"), message(5, "b", "2")};
        m_revision = 8; // something was deleted after them
        ChatSession session(*m_api);
        QSignalSpy history(&session, &ChatSession::historyLoaded);
        session.start();
        QTRY_COMPARE(m_eventQueries, QStringList{"since=8"});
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
        QTRY_COMPARE(m_eventQueries, (QStringList{"since=0", "since=9"}));
    }

    void editsAndDeletesOnce() {
        m_messages = {message(1, "tpyo", "1")};
        ChatSession session(*m_api);
        QSignalSpy history(&session, &ChatSession::historyLoaded);
        QSignalSpy edited(&session, &ChatSession::messageEdited);
        QSignalSpy deleted(&session, &ChatSession::messageDeleted);
        QSignalSpy received(&session, &ChatSession::messageReceived);
        session.start();
        QTRY_COMPARE(m_server->openConnections(), 1);
        session.edit(history[0][0].value<QList<Message>>()[0], "typo");
        QTRY_COMPARE(edited.size(), 1);
        QCOMPARE(edited[0][0].value<Message>().text, "typo");
        session.erase(1);
        QTRY_COMPARE(deleted.size(), 1);

        // The stream brings the edit late: it must not bring the message back.
        m_server->push(event(message(1, "typo", "1", 20)));
        m_server->push(event(message(2, "next", "2", 22)));
        QTRY_COMPARE(received.size(), 1);
        QCOMPARE(edited.size(), 1);
    }

    void takesChangesFromOtherDevices() {
        m_messages = {message(1, "before", "1"), message(2, "gone", "2")};
        ChatSession session(*m_api);
        QSignalSpy edited(&session, &ChatSession::messageEdited);
        QSignalSpy deleted(&session, &ChatSession::messageDeleted);
        session.start();
        QTRY_COMPARE(m_server->openConnections(), 1);
        m_server->push(event(message(1, "afterwards", "1", 3)));
        m_server->push("event: deleted\ndata: {\"id\":2,\"revision\":4}\n\n");
        QTRY_COMPARE(deleted.size(), 1);
        QCOMPARE(deleted[0][0].toLongLong(), 2);
        QCOMPARE(edited[0][0].value<Message>().text, "afterwards");
    }

    void givesTheTextBackWhenEditingFails() {
        m_refuseMessages = true;
        ChatSession session(*m_api);
        QSignalSpy failed(&session, &ChatSession::editFailed);
        Message old;
        old.id = 1;
        old.text = "old";
        session.edit(old, "new text");
        QVERIFY(failed.wait());
        QCOMPARE(failed[0][0].value<Message>().text, "new text");
        QCOMPARE(failed[0][1].toString(), "gone");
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
