#include "core/ChatJson.h"

#include <QJsonArray>
#include <algorithm>

namespace {

constexpr int kSha256HexLength = 64;

bool isSha256(const QString& text) {
    return text.size() == kSha256HexLength && std::ranges::all_of(text, [](QChar c) {
               return (c >= u'0' && c <= u'9') || (c >= u'a' && c <= u'f');
           });
}

bool isWebUrl(const QUrl& url) {
    return url.isValid() && (url.scheme() == u"https" || url.scheme() == u"http");
}

} // namespace

std::optional<Message> ChatJson::parseMessage(const QJsonObject& json) {
    Message message;
    message.id = json["id"].toInteger();
    message.revision = json["revision"].toInteger();
    message.clientId = json["clientId"].toString();
    message.deviceId = json["deviceId"].toString();
    message.deviceName = json["deviceName"].toString();
    message.text = json["text"].toString();
    message.createdAt = QDateTime::fromString(json["createdAt"].toString(), Qt::ISODateWithMs);
    message.editedAt = QDateTime::fromString(json["editedAt"].toString(), Qt::ISODateWithMs);
    if (message.id <= 0 || message.clientId.isEmpty() || !message.createdAt.isValid())
        return std::nullopt;
    if (json["attachment"].isObject()) {
        message.attachment = parseAttachment(json["attachment"].toObject());
        if (!message.attachment)
            return std::nullopt;
    }
    return message;
}

std::optional<Attachment> ChatJson::parseAttachment(const QJsonObject& json) {
    Attachment attachment;
    attachment.name = json["name"].toString();
    attachment.mime = json["mime"].toString();
    attachment.size = json["size"].toInteger(-1);
    attachment.sha256 = json["sha256"].toString();
    qint64 sizeOfParts = 0;
    for (const auto& value : json["parts"].toArray()) {
        const QJsonObject part = value.toObject();
        attachment.parts.append({.fileId = part["fileId"].toString(),
                                 .size = part["size"].toInteger(-1),
                                 .url = QUrl(part["url"].toString())});
        if (attachment.parts.last().size < 0 || !isWebUrl(attachment.parts.last().url))
            return std::nullopt;
        sizeOfParts += attachment.parts.last().size;
    }
    // The digest names a folder in the cache, so it must be nothing but a digest.
    if (attachment.name.isEmpty() || !isSha256(attachment.sha256) || attachment.parts.isEmpty() ||
        attachment.size != sizeOfParts) {
        return std::nullopt;
    }
    return attachment;
}

QJsonObject ChatJson::toJson(const NewMessage& message) {
    QJsonObject json{{"clientId", message.clientId}, {"text", message.text}};
    if (message.attachment) {
        QJsonArray parts;
        for (const AttachmentPart& part : message.attachment->parts) {
            parts.append(QJsonObject{{"fileId", part.fileId}, {"size", part.size}});
        }
        json["attachment"] = QJsonObject{{"name", message.attachment->name},
                                         {"mime", message.attachment->mime},
                                         {"size", message.attachment->size},
                                         {"sha256", message.attachment->sha256},
                                         {"parts", parts}};
    }
    return json;
}
