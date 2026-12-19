#pragma once

#include "core/ChatModels.h"

#include <QHash>
#include <QScrollArea>

class FileCache;
class MessageRow;
class MessageText;
class QNetworkAccessManager;
class QVBoxLayout;

/// The scrolling list of messages, with the ones being sent at the bottom.
class ConversationView final : public QScrollArea {
    Q_OBJECT

public:
    ConversationView(QString ownDeviceId, const FileCache& cache, QNetworkAccessManager& network,
                     QWidget* parent = nullptr);

    void prepend(const QList<Message>& messages);
    void append(const Message& message);
    /// Shows the new text; does nothing when the message is not here.
    void replace(const Message& message);
    void remove(qint64 id);
    void clear();
    void showOutgoing(const Outgoing& outgoing);
    void removeOutgoing(const QString& clientId);

signals:
    void olderWanted();
    void openRequested(const QUrl& url);
    void editRequested(const Message& message);
    void deleteRequested(const Message& message);
    void retryRequested(const QString& clientId);
    void discardRequested(const QString& clientId);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    /// Own bubbles sit at the right edge, the other devices' ones at the left.
    enum class Sender { ThisDevice, OtherDevice };

    QFrame* createBubble(Sender sender);
    MessageRow* createRow(const Message& message);
    QWidget* createOutgoingRow(const Outgoing& outgoing);
    QWidget* wrap(QFrame* bubble, Sender sender);
    MessageText* createText(const QString& text, QWidget* parent);
    [[nodiscard]] int textWidth() const;
    void keepPosition();

    QString m_ownDeviceId;
    const FileCache& m_cache;
    QNetworkAccessManager& m_network;
    QVBoxLayout* m_rows;
    /// By message id.
    QHash<qint64, MessageRow*> m_messages;
    QHash<QString, QWidget*> m_outgoing;
    bool m_atBottom = true;
    int m_distanceFromBottom = 0;
};
