#pragma once

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QObject>
#include <QUrl>
#include <QUrlQuery>
#include <functional>

class QNetworkReply;

struct ApiResult {
    /// 0 when the server was not reached.
    int status = 0;
    QJsonObject body;
    QString error;

    [[nodiscard]] bool ok() const { return status >= 200 && status < 300; }
};

/// Talks to the SillyBullet server as the signed-in user.
class ApiClient final : public QObject {
    Q_OBJECT

public:
    using Callback = std::function<void(const ApiResult&)>;

    explicit ApiClient(QUrl server, QObject* parent = nullptr);

    void setToken(const QString& token) { m_token = token; }
    [[nodiscard]] QUrl url(const QString& path, const QUrlQuery& query = {}) const;

    /// The callback is dropped when `context` dies first.
    void get(const QString& path, const QUrlQuery& query, QObject* context, Callback callback);
    void post(const QString& path, const QJsonObject& body, QObject* context, Callback callback);
    void patch(const QString& path, const QJsonObject& body, QObject* context, Callback callback);
    void remove(const QString& path, QObject* context, Callback callback);
    /// The live event stream; the caller owns the reply.
    QNetworkReply* openEvents(qint64 sinceRevision);
    /// For transfers with upload-api, which must never see the session token.
    QNetworkAccessManager& network() { return m_network; }

signals:
    /// The server no longer accepts the session.
    void unauthorized();

private:
    [[nodiscard]] QNetworkRequest request(const QUrl& url) const;
    void handle(QNetworkReply* reply, QObject* context, Callback callback);
    void watchAuthorization(QNetworkReply* reply);

    QUrl m_server;
    QString m_token;
    QNetworkAccessManager m_network;
};
