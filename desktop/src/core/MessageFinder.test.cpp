#include "core/MessageFinder.h"

#include "core/ApiClient.h"
#include "testing/FakeHttpServer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

class MessageFinderTest final : public QObject {
    Q_OBJECT

    QList<QUrlQuery> m_queries;
    int m_matches = 1;
    std::unique_ptr<FakeHttpServer> m_server;
    std::unique_ptr<ApiClient> m_api;

    /// `m_matches` messages with ids going down from `before`, each showing the text searched for.
    FakeResponse answer(const QUrlQuery& query) const {
        const int before = query.hasQueryItem("before") ? query.queryItemValue("before").toInt() : 1000;
        QJsonArray page;
        for (int id = before - m_matches; id < before; ++id) {
            page.append(QJsonObject{{"id", id},
                                    {"clientId", QString::number(id)},
                                    {"text", query.queryItemValue("search", QUrl::FullyDecoded)},
                                    {"createdAt", "2026-12-18T10:00:00.000Z"}});
        }
        return {.body = QJsonDocument(QJsonObject{{"messages", page}}).toJson()};
    }

    static QList<Message> messagesOf(const QSignalSpy& spy) { return spy[0][0].value<QList<Message>>(); }

private slots:
    void init() {
        m_queries.clear();
        m_matches = 1;
        m_server = std::make_unique<FakeHttpServer>([this](const FakeRequest& request) {
            m_queries.append(QUrlQuery(request.url));
            return answer(m_queries.last());
        });
        m_api = std::make_unique<ApiClient>(m_server->url());
    }

    void sendsTheTextUnchanged() {
        const QString text = QString::fromUtf8("100% C++ & żółć #1");
        MessageFinder search(*m_api);
        QSignalSpy found(&search, &MessageFinder::found);
        search.start(MessageFinder::byText(text));
        QVERIFY(found.wait());
        QCOMPARE(messagesOf(found)[0].text, text);
        QVERIFY(m_queries[0].toString(QUrl::FullyEncoded).contains("%2B%2B"));
    }

    void dropsTheAnswerToAnEarlierSearch() {
        MessageFinder search(*m_api);
        QSignalSpy found(&search, &MessageFinder::found);
        search.start(MessageFinder::byText("first"));
        search.start(MessageFinder::byText("second"));
        QTRY_COMPARE(m_queries.size(), 2);
        QTRY_COMPARE(found.size(), 1);
        QTest::qWait(30);
        QCOMPARE(found.size(), 1);
        QCOMPARE(messagesOf(found)[0].text, "second");
    }

    void continuesBeforeTheOldestMatch() {
        m_matches = 50; // a full page: there may be more
        MessageFinder search(*m_api);
        QSignalSpy found(&search, &MessageFinder::found);
        QSignalSpy older(&search, &MessageFinder::olderFound);
        search.start(MessageFinder::byText("x"));
        QVERIFY(found.wait());
        search.loadOlder();
        QVERIFY(older.wait());
        QCOMPARE(m_queries[1].queryItemValue("before"), "950");
    }

    void asksForNothingMoreAfterAShortPage() {
        MessageFinder search(*m_api);
        QSignalSpy found(&search, &MessageFinder::found);
        search.start(MessageFinder::byText("x"));
        QVERIFY(found.wait());
        search.loadOlder();
        QTest::qWait(30);
        QCOMPARE(m_queries.size(), 1);
    }
};

QTEST_GUILESS_MAIN(MessageFinderTest)
#include "MessageFinder.test.moc"
