#pragma once

#include "core/ChatSession.h"
#include "core/FileCache.h"

#include <QTemporaryDir>
#include <QWidget>

class ApiClient;
class Composer;
class ConversationView;
class QLabel;

/// The whole chat: who is signed in, the conversation, and the box to write in.
class ChatPage final : public QWidget {
    Q_OBJECT

public:
    ChatPage(ApiClient& api, const QString& deviceId, const QString& email, const QString& cacheFolder,
             QWidget* parent = nullptr);

    void start();

signals:
    void messageReceived(const Message& message);
    void openRequested(const QUrl& url);
    void logoutRequested();

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void sendFiles(const QStringList& paths);
    void sendImage(const QImage& image);
    void chooseFiles();

    ChatSession m_session;
    FileCache m_cache;
    /// Pasted pictures wait here as files until they are sent.
    QTemporaryDir m_pasted;
    QLabel* m_status;
    QLabel* m_error;
    ConversationView* m_conversation;
    Composer* m_composer;
};
