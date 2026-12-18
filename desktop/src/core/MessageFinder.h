#pragma once

#include "core/ChatModels.h"

#include <QObject>
#include <QUrlQuery>

class ApiClient;

/// Pages through the messages that match a filter, in the whole history: the server has it, the app may not.
class MessageFinder final : public QObject {
    Q_OBJECT

public:
    explicit MessageFinder(ApiClient& api, QObject* parent = nullptr);

    /// Messages with this in their text or file name.
    [[nodiscard]] static QUrlQuery byText(const QString& text);
    /// Photos and films.
    [[nodiscard]] static QUrlQuery media();

    /// Replaces the previous search; answers to that one are dropped.
    void start(const QUrlQuery& filter);
    void loadOlder();
    void stop();

signals:
    /// The newest matches, oldest first.
    void found(const QList<Message>& messages);
    void olderFound(const QList<Message>& messages);
    void failed(const QString& reason);

private:
    void requestPage();

    ApiClient& m_api;
    QUrlQuery m_filter;
    /// Of the oldest match so far; 0 before the first page.
    qint64 m_oldestId = 0;
    /// Tells the answers to the current search from late ones.
    int m_generation = 0;
    bool m_loading = false;
    bool m_hasOlder = false;
};
