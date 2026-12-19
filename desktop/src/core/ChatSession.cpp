#include "core/ChatSession.h"

#include "core/ChatJson.h"
#include "core/FileUpload.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QTimer>
#include <QUuid>

using namespace std::chrono_literals;

namespace {
constexpr int kPageSize = 200;
constexpr auto kHistoryRetry = 3s;

QString newClientId() {
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}
} // namespace

ChatSession::ChatSession(ApiClient& api, TransferOptions transfers, QObject* parent)
    : QObject(parent), m_api(api), m_transfers(transfers), m_events(api) {
    connect(&m_events, &EventStream::messageReceived, this, &ChatSession::accept);
    connect(&m_events, &EventStream::messageDeleted, this, &ChatSession::acceptDeletion);
    connect(&m_events, &EventStream::connectedChanged, this, &ChatSession::connectedChanged);
}

void ChatSession::start() {
    loadNewest();
}

void ChatSession::loadOlder() {
    if (!m_hasOlder || m_loading)
        return;
    const QUrlQuery query{{"limit", QString::number(kPageSize)}, {"before", QString::number(m_oldestId)}};
    requestPage(query, [this](const ApiResult& result) {
        // After a failure, scrolling asks again.
        if (result.ok())
            addPage(result.body["messages"].toArray());
    });
}

void ChatSession::loadNewest() {
    requestPage({{"limit", QString::number(kPageSize)}}, [this](const ApiResult& result) {
        if (!result.ok()) {
            QTimer::singleShot(kHistoryRetry, this, &ChatSession::loadNewest);
            return;
        }
        const QJsonArray page = result.body["messages"].toArray();
        addPage(page);
        m_events.start(result.body["revision"].toInteger());
    });
}

void ChatSession::requestPage(const QUrlQuery& query, std::function<void(const ApiResult&)> done) {
    m_loading = true;
    m_api.get("/api/messages", query, this, [this, done = std::move(done)](const ApiResult& result) {
        m_loading = false;
        done(result);
    });
}

void ChatSession::addPage(const QJsonArray& page) {
    QList<Message> messages;
    for (const auto& value : page) {
        const auto message = ChatJson::parseMessage(value.toObject());
        if (!message || m_revisions.contains(message->id))
            continue;
        m_revisions.insert(message->id, message->revision);
        messages.append(*message);
    }
    m_hasOlder = page.size() == kPageSize;
    if (!page.isEmpty())
        m_oldestId = page.first()["id"].toInteger();
    emit historyLoaded(messages);
}

void ChatSession::accept(const Message& message) {
    const auto known = m_revisions.constFind(message.id);
    const bool isNew = known == m_revisions.cend();
    // The answer to a request and the live stream both bring it.
    if (!isNew && *known >= message.revision)
        return;
    // An edited message from before the loaded ones comes when the user scrolls to it.
    if (isNew && m_hasOlder && message.id < m_oldestId)
        return;
    m_revisions.insert(message.id, message.revision);
    remove(message.clientId);
    if (isNew) {
        emit messageReceived(message);
    } else {
        emit messageEdited(message);
    }
}

void ChatSession::acceptDeletion(qint64 id, qint64 revision) {
    m_revisions.insert(id, revision);
    emit messageDeleted(id);
}

void ChatSession::edit(const Message& message, const QString& text) {
    const QString path = QString("/api/messages/%1").arg(message.id);
    m_api.patch(path, {{"text", text}}, this, [this, message, text](const ApiResult& result) {
        const auto edited = ChatJson::parseMessage(result.body["message"].toObject());
        if (result.ok() && edited) {
            accept(*edited);
            return;
        }
        Message attempted = message;
        attempted.text = text;
        emit editFailed(attempted, result.error);
    });
}

void ChatSession::erase(qint64 id) {
    m_api.remove(QString("/api/messages/%1").arg(id), this, [this, id](const ApiResult& result) {
        if (result.ok()) {
            acceptDeletion(id, result.body["revision"].toInteger());
        } else {
            emit eraseFailed(result.error);
        }
    });
}

void ChatSession::sendText(const QString& text) {
    if (text.trimmed().isEmpty())
        return;
    const QString clientId = newClientId();
    add({.clientId = clientId, .text = text, .filePath = {}, .error = {}});
    post(clientId);
}

void ChatSession::sendFile(const QString& path) {
    const QString clientId = newClientId();
    add({.clientId = clientId,
         .text = {},
         .filePath = path,
         .totalBytes = QFileInfo(path).size(),
         .error = {}});
    m_uploadQueue.enqueue(clientId);
    uploadNext();
}

void ChatSession::retry(const QString& clientId) {
    const auto pending = m_pending.find(clientId);
    if (pending == m_pending.end() || pending->outgoing.error.isEmpty())
        return;
    pending->outgoing.error.clear();
    emit outgoingChanged(pending->outgoing);
    if (pending->outgoing.filePath.isEmpty() || pending->attachment) {
        post(clientId);
    } else {
        m_uploadQueue.enqueue(clientId);
        uploadNext();
    }
}

void ChatSession::discard(const QString& clientId) {
    m_uploadQueue.removeAll(clientId);
    remove(clientId);
    if (m_uploadingId == clientId)
        finishUpload();
}

void ChatSession::add(const Outgoing& outgoing) {
    m_pending.insert(outgoing.clientId, {.outgoing = outgoing, .attachment = {}});
    emit outgoingChanged(outgoing);
}

void ChatSession::uploadNext() {
    if (m_upload || m_uploadQueue.isEmpty())
        return;
    m_uploadingId = m_uploadQueue.dequeue();
    m_upload = new FileUpload(m_api, m_pending[m_uploadingId].outgoing.filePath, m_transfers, this);
    connect(m_upload, &FileUpload::progressed, this, [this](qint64 sent, qint64 total) {
        Outgoing& outgoing = m_pending[m_uploadingId].outgoing;
        outgoing.sentBytes = sent;
        outgoing.totalBytes = total;
        emit outgoingChanged(outgoing);
    });
    connect(m_upload, &FileUpload::finished, this, [this](const Attachment& attachment) {
        m_pending[m_uploadingId].attachment = attachment;
        post(m_uploadingId);
        finishUpload();
    });
    connect(m_upload, &FileUpload::failed, this, [this](const QString& reason) {
        fail(m_uploadingId, reason);
        finishUpload();
    });
    m_upload->start();
}

void ChatSession::finishUpload() {
    m_upload->disconnect(this);
    m_upload->deleteLater();
    m_upload = nullptr;
    m_uploadingId.clear();
    // Not directly: this may run inside the start() of the upload that has just failed.
    QTimer::singleShot(0, this, &ChatSession::uploadNext);
}

void ChatSession::post(const QString& clientId) {
    const Pending& pending = m_pending[clientId];
    const NewMessage message{
        .clientId = clientId, .text = pending.outgoing.text, .attachment = pending.attachment};
    m_api.post("/api/messages", ChatJson::toJson(message), this, [this, clientId](const ApiResult& result) {
        const auto saved = ChatJson::parseMessage(result.body["message"].toObject());
        if (result.ok() && saved) {
            accept(*saved);
        } else {
            fail(clientId,
                 result.ok() ? tr("The server sent an answer this app does not understand") : result.error);
        }
    });
}

void ChatSession::fail(const QString& clientId, const QString& reason) {
    const auto pending = m_pending.find(clientId);
    if (pending == m_pending.end())
        return;
    pending->outgoing.error = reason.isEmpty() ? tr("Sending failed") : reason;
    emit outgoingChanged(pending->outgoing);
}

void ChatSession::remove(const QString& clientId) {
    if (m_pending.remove(clientId))
        emit outgoingRemoved(clientId);
}
