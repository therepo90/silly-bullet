#include "core/ApiClient.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <utility>

using namespace std::chrono_literals;

namespace {
constexpr auto kTimeout = 30s;
constexpr int kUnauthorized = 401;
} // namespace

ApiClient::ApiClient(QUrl server, QObject* parent) : QObject(parent), m_server(std::move(server)) {}

QUrl ApiClient::url(const QString& path, const QUrlQuery& query) const {
    QUrl url = m_server;
    QString base = m_server.path();
    while (base.endsWith(u'/'))
        base.chop(1);
    url.setPath(base + path);
    url.setQuery(query);
    return url;
}

QNetworkRequest ApiClient::request(const QUrl& url) const {
    QNetworkRequest request(url);
    if (!m_token.isEmpty())
        request.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    return request;
}

void ApiClient::get(const QString& path, const QUrlQuery& query, QObject* context, Callback callback) {
    QNetworkRequest get = request(url(path, query));
    get.setTransferTimeout(kTimeout);
    handle(m_network.get(get), context, std::move(callback));
}

void ApiClient::post(const QString& path, const QJsonObject& body, QObject* context, Callback callback) {
    QNetworkRequest post = request(url(path));
    post.setTransferTimeout(kTimeout);
    post.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    handle(m_network.post(post, QJsonDocument(body).toJson(QJsonDocument::Compact)), context,
           std::move(callback));
}

void ApiClient::patch(const QString& path, const QJsonObject& body, QObject* context, Callback callback) {
    QNetworkRequest patch = request(url(path));
    patch.setTransferTimeout(kTimeout);
    patch.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    const QByteArray json = QJsonDocument(body).toJson(QJsonDocument::Compact);
    handle(m_network.sendCustomRequest(patch, "PATCH", json), context, std::move(callback));
}

void ApiClient::remove(const QString& path, QObject* context, Callback callback) {
    QNetworkRequest remove = request(url(path));
    remove.setTransferTimeout(kTimeout);
    handle(m_network.deleteResource(remove), context, std::move(callback));
}

QNetworkReply* ApiClient::openEvents(qint64 sinceRevision) {
    QNetworkRequest events = request(url("/api/events", {{"since", QString::number(sinceRevision)}}));
    events.setRawHeader("Accept", "text/event-stream");
    events.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    QNetworkReply* reply = m_network.get(events);
    watchAuthorization(reply);
    return reply;
}

void ApiClient::handle(QNetworkReply* reply, QObject* context, Callback callback) {
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::finished, context, [reply, callback = std::move(callback)] {
        ApiResult result;
        result.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        result.body = QJsonDocument::fromJson(reply->readAll()).object();
        if (!result.ok()) {
            result.error =
                result.status == 0 ? tr("Cannot reach the server") : result.body["error"].toString();
            if (result.error.isEmpty())
                result.error = tr("The server answered with error %1").arg(result.status);
        }
        callback(result);
    });
    watchAuthorization(reply);
}

void ApiClient::watchAuthorization(QNetworkReply* reply) {
    // A late answer to a request of the previous session says nothing about the current one.
    connect(reply, &QNetworkReply::finished, this, [this, reply, token = m_token] {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == kUnauthorized && !token.isEmpty() && token == m_token)
            emit unauthorized();
    });
}
