#include "core/MessageFinder.h"

#include "core/ApiClient.h"
#include "core/ChatJson.h"

#include <QJsonArray>

namespace {
constexpr int kPageSize = 50;
} // namespace

MessageFinder::MessageFinder(ApiClient& api, QObject* parent) : QObject(parent), m_api(api) {}

QUrlQuery MessageFinder::byText(const QString& text) {
    // QUrlQuery leaves "+" as it is, which the server would read as a space.
    return {{"search", QString::fromLatin1(QUrl::toPercentEncoding(text))}};
}

QUrlQuery MessageFinder::media() {
    return {{"kind", "media"}};
}

void MessageFinder::start(const QUrlQuery& filter) {
    stop();
    m_filter = filter;
    requestPage();
}

void MessageFinder::stop() {
    ++m_generation;
    m_oldestId = 0;
    m_loading = false;
    m_hasOlder = false;
}

void MessageFinder::loadOlder() {
    if (m_hasOlder && !m_loading)
        requestPage();
}

void MessageFinder::requestPage() {
    m_loading = true;
    QUrlQuery query = m_filter;
    query.addQueryItem("limit", QString::number(kPageSize));
    if (m_oldestId > 0)
        query.addQueryItem("before", QString::number(m_oldestId));
    m_api.get("/api/messages", query, this, [this, generation = m_generation](const ApiResult& result) {
        if (generation != m_generation)
            return;
        m_loading = false;
        if (!result.ok()) {
            emit failed(result.error);
            return;
        }
        const QJsonArray page = result.body["messages"].toArray();
        QList<Message> messages;
        for (const auto& value : page) {
            if (const auto message = ChatJson::parseMessage(value.toObject()))
                messages.append(*message);
        }
        const bool first = m_oldestId == 0;
        m_hasOlder = page.size() == kPageSize;
        if (!page.isEmpty())
            m_oldestId = page.first()["id"].toInteger();
        if (first) {
            emit found(messages);
        } else {
            emit olderFound(messages);
        }
    });
}
