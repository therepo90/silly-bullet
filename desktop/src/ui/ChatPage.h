#pragma once

#include "core/ChatSession.h"
#include "core/FileCache.h"
#include "core/MessageFinder.h"

#include <QTemporaryDir>
#include <QTimer>
#include <QWidget>

class ApiClient;
class Composer;
class ConversationView;
class MediaGallery;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;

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
    /// Shows the matches instead of the conversation while something is typed in the search field.
    void updateSearch();
    void showFound(const QList<Message>& messages);
    void toggleGallery();
    /// Puts the text into the composer, which then saves instead of sending.
    void beginEdit(const Message& message);
    /// Gives back what was being written before.
    void endEdit();
    void askToDelete(const Message& message);
    void showError(const QString& text);
    /// Leaves the search and the gallery.
    void showConversation();

    ChatSession m_session;
    MessageFinder m_search;
    /// Waits for a pause in typing.
    QTimer m_searchDelay;
    FileCache m_cache;
    /// Pasted pictures wait here as files until they are sent.
    QTemporaryDir m_pasted;
    QLabel* m_status;
    QLabel* m_error;
    QWidget* m_editBar;
    std::optional<Message> m_edited;
    QString m_draft;
    QLineEdit* m_searchField;
    QStackedWidget* m_views;
    ConversationView* m_conversation;
    ConversationView* m_matches;
    QLabel* m_noMatches;
    MediaGallery* m_gallery;
    QPushButton* m_media;
    Composer* m_composer;
};
