#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QUrl>
#include <chrono>
#include <optional>

/// One piece of a file in upload-api; the parts joined in order are the original file.
struct AttachmentPart {
    QString fileId;
    qint64 size = 0;
    QUrl url;
};

struct Attachment {
    QString name;
    QString mime;
    qint64 size = 0;
    /// Hex digest of the whole original file.
    QString sha256;
    QList<AttachmentPart> parts;
};

struct NewMessage {
    /// Chosen here, so that a retried send does not create a second message.
    QString clientId;
    QString text;
    std::optional<Attachment> attachment;
};

struct Message {
    qint64 id = 0;
    /// Grows with every change of any message.
    qint64 revision = 0;
    QString clientId;
    QString deviceId;
    QString deviceName;
    QString text;
    std::optional<Attachment> attachment;
    QDateTime createdAt;
    /// Invalid when it was never edited.
    QDateTime editedAt;
};

/// A message on its way to the server.
struct Outgoing {
    QString clientId;
    QString text;
    QString filePath;
    qint64 sentBytes = 0;
    qint64 totalBytes = 0;
    /// Empty while it is being sent.
    QString error;
};

enum class MediaKind { Image, Video, File };

/// How hard file transfers try before they give up.
struct TransferOptions {
    int attempts = 4;
    std::chrono::milliseconds retryDelay{1500};
};
