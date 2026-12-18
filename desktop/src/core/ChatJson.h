#pragma once

#include "core/ChatModels.h"

#include <QJsonObject>

/// The JSON of the server's API.
class ChatJson final {
public:
    /// Nothing when a required field is missing or malformed.
    [[nodiscard]] static std::optional<Message> parseMessage(const QJsonObject& json);
    [[nodiscard]] static QJsonObject toJson(const NewMessage& message);

private:
    [[nodiscard]] static std::optional<Attachment> parseAttachment(const QJsonObject& json);
};
