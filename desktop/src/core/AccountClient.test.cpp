#include "core/AccountClient.h"

#include "testing/FakeHttpServer.h"

#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

class AccountClientTest final : public QObject {
    Q_OBJECT

    FakeResponse m_answer;
    QString m_path;
    QJsonObject m_body;
    std::unique_ptr<FakeHttpServer> m_server;
    std::unique_ptr<ApiClient> m_api;

private slots:
    void init() {
        m_server = std::make_unique<FakeHttpServer>([this](const FakeRequest& request) {
            m_path = request.url.path();
            m_body = QJsonDocument::fromJson(request.body).object();
            return m_answer;
        });
        m_api = std::make_unique<ApiClient>(m_server->url());
    }

    void signsInAsThisDevice() {
        m_answer = {.body = R"({"token":"session","user":{"email":"a@example.com"}})"};
        AccountClient accounts(*m_api, "device", "PC");
        QSignalSpy signedIn(&accounts, &AccountClient::signedIn);
        accounts.signIn("A@example.com", "secret");
        QVERIFY(signedIn.wait());
        QCOMPARE(signedIn[0][0].toString(), "session");
        QCOMPARE(signedIn[0][1].toString(), "a@example.com");
        QCOMPARE(m_path, "/auth/login");
        QCOMPARE(m_body["deviceId"].toString(), "device");
        QCOMPARE(m_body["deviceName"].toString(), "PC");
    }

    void asksForTheCodeOfAnUnconfirmedAddress() {
        m_answer = {.status = 403, .body = R"({"error":"Confirm","code":"email_not_verified"})"};
        AccountClient accounts(*m_api, "device", "PC");
        QSignalSpy needed(&accounts, &AccountClient::verificationNeeded);
        QSignalSpy failed(&accounts, &AccountClient::failed);
        accounts.signIn("a@example.com", "secret");
        QVERIFY(needed.wait());
        QCOMPARE(failed.size(), 0);
    }

    void reportsWhatTheServerSays() {
        m_answer = {.status = 401, .body = R"({"error":"Wrong e-mail or password"})"};
        AccountClient accounts(*m_api, "device", "PC");
        QSignalSpy failed(&accounts, &AccountClient::failed);
        accounts.signIn("a@example.com", "secret");
        QVERIFY(failed.wait());
        QCOMPARE(failed[0][0].toString(), "Wrong e-mail or password");
    }
};

QTEST_GUILESS_MAIN(AccountClientTest)
#include "AccountClient.test.moc"
