#pragma once

#include "core/ApiClient.h"
#include "core/ChatModels.h"
#include "core/EventStream.h"

#include <QHash>
#include <QObject>
#include <QQueue>

class FileUpload;

/// The conversation of the signed-in user: history, live messages, and messages being sent.
class ChatSession final : public QObject {
    Q_OBJECT

public:
    explicit ChatSession(ApiClient& api, TransferOptions transfers = {}, QObject* parent = nullptr);

    void start();
    /// Does nothing when everything is loaded or a page is already on its way.
    void loadOlder();

    void sendText(const QString& text);
    /// Files go one after another, so that ten films do not compete for the connection.
    void sendFile(const QString& path);
    void retry(const QString& clientId);
    /// Changes the text of a message on every device.
    void edit(const Message& message, const QString& text);
    /// Deletes a message on every device.
    void erase(qint64 id);
    /// Cancels a message that is still being sent, or forgets a failed one.
    void discard(const QString& clientId);

signals:
    /// Older messages, oldest first. The first page comes this way too.
    void historyLoaded(const QList<Message>& messages);
    void messageReceived(const Message& message);
    void messageEdited(const Message& message);
    void messageDeleted(qint64 id);
    /// `attempted` carries the text that was not saved.
    void editFailed(const Message& attempted, const QString& reason);
    void eraseFailed(const QString& reason);
    void outgoingChanged(const Outgoing& outgoing);
    void outgoingRemoved(const QString& clientId);
    void connectedChanged(bool connected);

private:
    struct Pending {
        Outgoing outgoing;
        /// Set once the file is in upload-api: a retry must not send it again.
        std::optional<Attachment> attachment;
    };

    void loadNewest();
    void requestPage(const QUrlQuery& query, std::function<void(const ApiResult&)> done);
    /// Keeps and announces the messages of a page.
    void addPage(const QJsonArray& page);
    /// A new or edited message, from the stream or from the answer to a request.
    void accept(const Message& message);
    void acceptDeletion(qint64 id, qint64 revision);
    void add(const Outgoing& outgoing);
    void uploadNext();
    void post(const QString& clientId);
    void fail(const QString& clientId, const QString& reason);
    void remove(const QString& clientId);
    void finishUpload();

    ApiClient& m_api;
    TransferOptions m_transfers;
    EventStream m_events;
    /// By message id; also of deleted ones, so that a late answer does not bring them back.
    QHash<qint64, qint64> m_revisions;
    QHash<QString, Pending> m_pending;
    QQueue<QString> m_uploadQueue;
    QString m_uploadingId;
    FileUpload* m_upload = nullptr;
    qint64 m_oldestId = 0;
    bool m_loading = false;
    bool m_hasOlder = false;
};
